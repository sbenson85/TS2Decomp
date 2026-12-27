// The libjpeg 6a and libpng 1.0.5 (with zlib 1.1.3) we link (ts2libjpeg, ts2libpng, ts2zlib; CMakeLists.txt) against the copies in the
// image: the same pictures through the same calls on an object of each library, each writing a log; the logs, the files and the
// pixels must be equal. Library code, so no status row rests on this: it says that swapping the libraries changes nothing, also
// for files the codecs' own writers cannot make (tests/gz_gimex_jpeg.cpp and gz_gimex_png.cpp cover those), and that every entry
// of the hook table that sends the image's copies to ours (src/hook/tables/GimexLibrariesRedirect.cpp) names the right pair. The
// image's functions are found through that table and called as they are here (no hook, no patch), so each library runs whole on
// its own side.
//
// JPEG: gray, YCbCr, RGB, CMYK and YCCK; sampling factors; baseline, optimised and progressive scans; restart intervals; input
// smoothing; every DCT method; on reading, scaling, both upsamplers, block smoothing and colour quantisation; damaged files. The stream
// source and destination are the game's (GimexJpegStream), over a fake cIGZFile.
// PNG: every colour type and bit depth, interlaced or not; every filter; zlib's levels, strategies, windows and memory levels; the
// ancillary chunks; the reading transformations the codec asks for; damaged files.
//
// Kept out: a PNG with an sRGB chunk and another gamma or other primaries than sRGB's: libpng prints them to stderr, and the C
// runtime of the image has none in the harness.
#define NOMINMAX
#include "difftest.h"
#include "gz_gimex_stream.h"

#include "game/game.h"
#include "gz/GimexJpegStream.h"
#include "hook/hooks.h"

#define PNG_INTERNAL // the ways to set zlib's parameters, whose setters the image does not have
#include <png.h>

#include <algorithm>
#include <csetjmp>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace gimexstream;

bool gImage = false; // whose libraries run
std::vector<std::string> gLog;
std::set<std::string> gUsed; // the hook entries the pictures went through
jmp_buf gFailed;             // where a library's fatal error goes

// The running library's function: ours, or the one the hook table replaces with it.
template <class Fn> Fn *On(Fn *ours)
{
    for (const HookSpec *hook : RegisteredHooks()) {
        if (hook->replacement != reinterpret_cast<const void *>(ours)) continue;
        gUsed.insert(hook->name);
        return gImage ? reinterpret_cast<Fn *>(GameAddress<void>(hook->rva)) : ours;
    }
    std::abort(); // use only what the table holds
}

void Log(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

struct Result {
    std::vector<std::string> log;
    Bytes bytes; // the file written, or the pixels read
};

// Runs `scenario` on each side and compares; returns ours.
template <class Scenario> Result Compare(difftest::Context &ctx, const char *what, uint32_t seed, Scenario scenario)
{
    Result sides[2];
    for (int side = 0; side < 2; ++side) {
        gImage = side == 0;
        gLog.clear();
        scenario(sides[side].bytes);
        sides[side].log = gLog;
    }
    gImage = false;
    ++ctx.cases;
    if (sides[0].log != sides[1].log) {
        size_t at = 0;
        while (at < sides[0].log.size() && at < sides[1].log.size() && sides[0].log[at] == sides[1].log[at]) ++at;
        ctx.Fail("%s %u, line %zu: image '%s', ours '%s'", what, seed, at, at < sides[0].log.size() ? sides[0].log[at].c_str() : "",
                 at < sides[1].log.size() ? sides[1].log[at].c_str() : "");
    } else if (sides[0].bytes != sides[1].bytes) {
        size_t at = 0;
        while (at < sides[0].bytes.size() && at < sides[1].bytes.size() && sides[0].bytes[at] == sides[1].bytes[at]) ++at;
        ctx.Fail("%s %u: the bytes differ at %zu of %zu / %zu", what, seed, at, sides[0].bytes.size(), sides[1].bytes.size());
    }
    return sides[1];
}

void FailUnused(difftest::Context &ctx, const char *prefix)
{
    for (const HookSpec *hook : RegisteredHooks())
        if (std::strncmp(hook->name, prefix, std::strlen(prefix)) == 0 && !gUsed.contains(hook->name))
            ctx.Fail("no picture calls %s", hook->name);
}

// A picture's samples: noise, a slope, stripes or flat.
Bytes Samples(std::mt19937 &r, size_t size)
{
    Bytes samples(size);
    const uint32_t kind = Roll(r, 4), step = 1 + Roll(r, 9), stripe = 1 + Roll(r, 60);
    for (size_t i = 0; i < size; ++i) {
        const uint32_t at = static_cast<uint32_t>(i);
        samples[i] = static_cast<uint8_t>(kind == 0 ? r() : kind == 1 ? at / step + r() % 3 : kind == 2 ? at / stripe * 37 : 0x55);
    }
    return samples;
}

void Damage(std::mt19937 &r, Bytes &file, size_t from)
{
    if (file.size() <= from) return;
    const uint32_t room = static_cast<uint32_t>(file.size() - from);
    if (Roll(r, 3) == 0) {
        file.resize(from + Roll(r, room));
        return;
    }
    for (uint32_t i = 1 + Roll(r, 4); i > 0; --i) file[from + Roll(r, room)] = static_cast<uint8_t>(r());
}

// ---- JPEG ----

void __cdecl JpegFailed(j_common_ptr cinfo)
{
    char text[JMSG_LENGTH_MAX];
    cinfo->err->format_message(cinfo, text);
    Log("error %d: %s", cinfo->err->msg_code, text);
    longjmp(gFailed, 1);
}
void __cdecl JpegMessage(j_common_ptr cinfo, int level)
{
    char text[JMSG_LENGTH_MAX];
    if (level < 0) ++cinfo->err->num_warnings;
    cinfo->err->format_message(cinfo, text);
    Log("message %d at %d: %s", cinfo->err->msg_code, level, text);
}

struct JpegPlan {
    int width, height, components;
    J_COLOR_SPACE space, fileSpace;
    int quality;
    JpegBoolean baseline, optimize, progressive;
    int horizontal[4], vertical[4];
    unsigned restart;
    int restartRows, smoothing;
    J_DCT_METHOD dct;
    Bytes samples, comment;
};

JpegPlan PlanJpeg(std::mt19937 &r)
{
    JpegPlan plan{};
    plan.width = 1 + static_cast<int>(Roll(r, 90));
    plan.height = 1 + static_cast<int>(Roll(r, 70));
    static const struct {
        int components;
        J_COLOR_SPACE space, fileSpace;
    } kSpaces[] = {{1, JCS_GRAYSCALE, JCS_GRAYSCALE}, {3, JCS_RGB, JCS_YCbCr},   {3, JCS_RGB, JCS_YCbCr},
                   {3, JCS_RGB, JCS_GRAYSCALE},       {3, JCS_RGB, JCS_RGB},     {3, JCS_YCbCr, JCS_YCbCr},
                   {4, JCS_CMYK, JCS_CMYK},           {4, JCS_CMYK, JCS_YCCK},   {4, JCS_YCCK, JCS_YCCK}};
    const auto &space = kSpaces[Roll(r, static_cast<uint32_t>(std::size(kSpaces)))];
    plan.components = space.components;
    plan.space = space.space;
    plan.fileSpace = space.fileSpace;
    plan.quality = static_cast<int>(Roll(r, 101));
    plan.baseline = Roll(r, 3) != 0;
    plan.optimize = Roll(r, 3) == 0;
    plan.progressive = Roll(r, 3) == 0;
    for (int i = 0; i < 4; ++i) {
        plan.horizontal[i] = 1 + static_cast<int>(Roll(r, i == 0 ? 3 : 2));
        plan.vertical[i] = 1 + static_cast<int>(Roll(r, 2));
    }
    plan.restart = Roll(r, 4) == 0 ? 1 + Roll(r, 9) : 0;
    plan.restartRows = Roll(r, 5) == 0 ? 1 + static_cast<int>(Roll(r, 3)) : 0;
    plan.smoothing = Roll(r, 4) == 0 ? static_cast<int>(Roll(r, 101)) : 0;
    plan.dct = static_cast<J_DCT_METHOD>(Roll(r, 3));
    plan.samples = Samples(r, static_cast<size_t>(plan.width * plan.height * plan.components));
    if (Roll(r, 2)) RandomBytes(r, plan.comment, Roll(r, 40));
    return plan;
}

// The file's colour space where it is not the one jpeg_set_defaults picks: what jpeg_set_colorspace does (which the image's
// callers do not use, so it is not in the table).
void SetFileSpace(jpeg_compress_struct &cinfo, J_COLOR_SPACE space)
{
    if (space == cinfo.jpeg_color_space) return;
    cinfo.jpeg_color_space = space;
    cinfo.write_JFIF_header = space == JCS_GRAYSCALE;
    cinfo.write_Adobe_marker = space != JCS_GRAYSCALE;
    cinfo.num_components = space == JCS_GRAYSCALE ? 1 : cinfo.input_components;
    for (int i = 0; i < cinfo.num_components; ++i) {
        jpeg_component_info &component = cinfo.comp_info[i];
        component.component_id = i + 1;
        component.quant_tbl_no = component.dc_tbl_no = component.ac_tbl_no = space == JCS_YCCK && (i == 1 || i == 2);
    }
}

// A progressive script: the DC of each component, its other coefficients in parts, then the refinements.
void SetProgressive(jpeg_compress_struct &cinfo)
{
    static jpeg_scan_info scans[32];
    int count = 0;
    const auto scan = [&](int component, int start, int end, int high, int low) {
        scans[count++] = {1, {component}, start, end, high, low};
    };
    for (int i = 0; i < cinfo.num_components; ++i) scan(i, 0, 0, 0, 1);
    for (int i = 0; i < cinfo.num_components; ++i) {
        scan(i, 1, 5, 0, 2);
        scan(i, 6, 63, 0, 2);
        scan(i, 1, 63, 2, 1);
    }
    for (int i = 0; i < cinfo.num_components; ++i) scan(i, 0, 0, 1, 0);
    for (int i = 0; i < cinfo.num_components; ++i) scan(i, 1, 63, 1, 0);
    cinfo.scan_info = scans;
    cinfo.num_scans = count;
}

void WriteJpeg(const JpegPlan &plan, Bytes &file)
{
    Stream stream(Bytes{});
    jpeg_compress_struct cinfo;
    jpeg_error_mgr errors;
    std::memset(&cinfo, 0, sizeof cinfo);
    cinfo.err = On(&jpeg_std_error)(&errors);
    errors.error_exit = &JpegFailed;
    errors.emit_message = &JpegMessage;
    if (setjmp(gFailed) == 0) {
        On(&jpeg_CreateCompress)(&cinfo, JPEG_LIB_VERSION, sizeof cinfo);
        On(&gimex::jpeg::SetStreamDestination)(&cinfo, stream.Get());
        cinfo.image_width = static_cast<JDIMENSION>(plan.width);
        cinfo.image_height = static_cast<JDIMENSION>(plan.height);
        cinfo.input_components = plan.components;
        cinfo.in_color_space = plan.space;
        On(&jpeg_set_defaults)(&cinfo);
        On(&jpeg_set_quality)(&cinfo, plan.quality, plan.baseline);
        SetFileSpace(cinfo, plan.fileSpace);
        for (int i = 0; i < cinfo.num_components; ++i) {
            cinfo.comp_info[i].h_samp_factor = plan.horizontal[i];
            cinfo.comp_info[i].v_samp_factor = plan.vertical[i];
        }
        cinfo.optimize_coding = plan.optimize;
        cinfo.smoothing_factor = plan.smoothing;
        cinfo.dct_method = plan.dct;
        cinfo.restart_interval = plan.restart;
        cinfo.restart_in_rows = plan.restartRows;
        if (plan.progressive) SetProgressive(cinfo);
        On(&jpeg_start_compress)(&cinfo, TRUE);
        if (!plan.comment.empty()) {
            On(&jpeg_write_marker)(&cinfo, JPEG_COM, plan.comment.data(), static_cast<unsigned>(plan.comment.size()));
            On(&jpeg_write_marker)(&cinfo, JPEG_APP0 + 5, plan.comment.data(), static_cast<unsigned>(plan.comment.size()));
        }
        const JDIMENSION rowBytes = cinfo.image_width * static_cast<JDIMENSION>(plan.components);
        while (cinfo.next_scanline < cinfo.image_height) {
            const JDIMENSION left = std::min<JDIMENSION>(cinfo.image_height - cinfo.next_scanline, 3);
            JSAMPROW rows[3] = {};
            for (JDIMENSION i = 0; i < left; ++i) rows[i] = const_cast<JSAMPROW>(plan.samples.data()) + (cinfo.next_scanline + i) * rowBytes;
            On(&jpeg_write_scanlines)(&cinfo, rows, left);
        }
        On(&jpeg_finish_compress)(&cinfo);
        Log("written");
    }
    Log("%ld warnings, %d stray calls", errors.num_warnings, stream.file.stray);
    On(&jpeg_destroy_decompress)(reinterpret_cast<j_decompress_ptr>(&cinfo)); // the image has one body for both objects
    file = stream.file.written;
}

// Logs a marker, reading its data through the source as the codec's own marker handler does.
JpegBoolean __cdecl JpegMarker(j_decompress_ptr cinfo)
{
    unsigned length = 0;
    uint32_t sum = 0;
    unsigned left = 2;
    for (unsigned i = 0; i < left; ++i) {
        if (cinfo->src->bytes_in_buffer == 0 && !cinfo->src->fill_input_buffer(cinfo)) return FALSE;
        --cinfo->src->bytes_in_buffer;
        const JOCTET byte = *cinfo->src->next_input_byte++;
        if (i < 2) length = length << 8 | byte;
        if (i == 1) left = std::max(length, 2u);
        sum = sum * 31 + byte;
    }
    Log("marker %x, %u bytes, sum %x", cinfo->unread_marker, length, sum);
    return TRUE;
}

struct JpegReadPlan {
    int space; // 0: the library's choice, 1: the file's, 2: gray
    unsigned scale;
    J_DCT_METHOD dct;
    JpegBoolean fancy, smooth, quantize, twoPass;
    J_DITHER_MODE dither;
    int colours;
};

JpegReadPlan PlanJpegRead(std::mt19937 &r)
{
    JpegReadPlan plan{};
    plan.space = static_cast<int>(Roll(r, 3));
    plan.scale = 1u << Roll(r, 4);
    plan.dct = static_cast<J_DCT_METHOD>(Roll(r, 3));
    plan.fancy = Roll(r, 2) != 0;
    plan.smooth = Roll(r, 2) != 0;
    plan.quantize = Roll(r, 4) == 0;
    plan.twoPass = Roll(r, 2) != 0;
    plan.dither = static_cast<J_DITHER_MODE>(Roll(r, 3));
    plan.colours = 8 + static_cast<int>(Roll(r, 249));
    return plan;
}

constexpr uint32_t kLargestSide = 400; // a damaged header can claim any size: its log says enough

void ReadJpeg(const Bytes &file, const JpegReadPlan &plan, Bytes &pixels)
{
    Stream stream(file);
    jpeg_decompress_struct cinfo;
    jpeg_error_mgr errors;
    std::memset(&cinfo, 0, sizeof cinfo);
    cinfo.err = On(&jpeg_std_error)(&errors);
    errors.error_exit = &JpegFailed;
    errors.emit_message = &JpegMessage;
    if (setjmp(gFailed) == 0) {
        On(&jpeg_CreateDecompress)(&cinfo, JPEG_LIB_VERSION, sizeof cinfo);
        On(&gimex::jpeg::SetStreamSource)(&cinfo, stream.Get());
        On(&jpeg_set_marker_processor)(&cinfo, JPEG_APP0 + 5, &JpegMarker);
        Log("header %d", On(&jpeg_read_header)(&cinfo, TRUE));
        Log("%ux%u, %d components, space %d as %d, progressive %d, restart %u, JFIF %d (%d %d %d), Adobe %d (%d)", cinfo.image_width,
            cinfo.image_height, cinfo.num_components, cinfo.jpeg_color_space, cinfo.out_color_space, cinfo.progressive_mode,
            cinfo.restart_interval, cinfo.saw_JFIF_marker, cinfo.density_unit, cinfo.X_density, cinfo.Y_density, cinfo.saw_Adobe_marker,
            cinfo.Adobe_transform);
        if (cinfo.image_width > kLargestSide || cinfo.image_height > kLargestSide) longjmp(gFailed, 1);
        if (plan.space == 1) cinfo.out_color_space = cinfo.jpeg_color_space;
        if (plan.space == 2) cinfo.out_color_space = JCS_GRAYSCALE;
        cinfo.scale_num = 1;
        cinfo.scale_denom = plan.scale;
        cinfo.dct_method = plan.dct;
        cinfo.do_fancy_upsampling = plan.fancy;
        cinfo.do_block_smoothing = plan.smooth;
        cinfo.quantize_colors = plan.quantize;
        cinfo.two_pass_quantize = plan.twoPass;
        cinfo.dither_mode = plan.dither;
        cinfo.desired_number_of_colors = plan.colours;
        Log("started %d", On(&jpeg_start_decompress)(&cinfo));
        Log("out %ux%u, %d of %d components, %d colours", cinfo.output_width, cinfo.output_height, cinfo.output_components,
            cinfo.out_color_components, cinfo.quantize_colors ? cinfo.actual_number_of_colors : 0);
        const size_t rowBytes = static_cast<size_t>(cinfo.output_width) * static_cast<size_t>(cinfo.output_components);
        pixels.assign(rowBytes * cinfo.output_height, 0xc3);
        while (cinfo.output_scanline < cinfo.output_height) {
            JSAMPROW row = pixels.data() + rowBytes * cinfo.output_scanline;
            On(&jpeg_read_scanlines)(&cinfo, &row, 1);
        }
        for (int c = 0; cinfo.quantize_colors && c < cinfo.out_color_components; ++c)
            pixels.insert(pixels.end(), cinfo.colormap[c], cinfo.colormap[c] + cinfo.actual_number_of_colors);
        Log("finished %d", On(&jpeg_finish_decompress)(&cinfo));
    }
    Log("%ld warnings, position %u, %d stray calls", errors.num_warnings, stream.file.pos, stream.file.stray);
    On(&jpeg_destroy_decompress)(&cinfo);
}

// ---- PNG ----

void __cdecl PngFailed(png_structp, png_const_charp message)
{
    Log("error: %s", message);
    longjmp(gFailed, 1);
}
void __cdecl PngWarned(png_structp, png_const_charp message)
{
    Log("warning: %s", message);
}

// The library's blocks, freed after a run whatever became of it; new ones hold a fixed byte.
std::vector<void *> gBlocks;

png_voidp __cdecl PngAllocate(png_structp, png_size_t size)
{
    void *const block = std::malloc(size ? size : 1);
    if (!block) return nullptr;
    std::memset(block, 0xa5, size);
    gBlocks.push_back(block);
    return block;
}
void __cdecl PngFree(png_structp, png_voidp block)
{
    const auto at = std::find(gBlocks.begin(), gBlocks.end(), block);
    if (at == gBlocks.end()) {
        Log("a stray free");
        return;
    }
    gBlocks.erase(at);
    std::free(block);
}
void LogKept()
{
    Log("%zu blocks kept", gBlocks.size());
    for (void *block : gBlocks) std::free(block);
    gBlocks.clear();
}

struct PngFile {
    Bytes data;
    size_t at = 0;
};
void __cdecl PngRead(png_structp png, png_bytep to, png_size_t size)
{
    PngFile &file = *static_cast<PngFile *>(On(&png_get_io_ptr)(png));
    if (file.data.size() - file.at < size) On(&png_error)(png, "the file ends");
    std::memcpy(to, file.data.data() + file.at, size);
    file.at += size;
}
void __cdecl PngWrite(png_structp png, png_bytep from, png_size_t size)
{
    PngFile &file = *static_cast<PngFile *>(On(&png_get_io_ptr)(png));
    file.data.insert(file.data.end(), from, from + size);
}
void __cdecl PngFlush(png_structp)
{
    Log("flush");
}

struct PngPlan {
    png_uint_32 width, height;
    int type, depth;
    bool interlaced;
    int filters, level, strategy, windowBits, memoryLevel; // below 0: the library's own
    uint32_t chunks;
    Bytes samples, text;
    uint32_t values[8];
};

int PngChannels(int type)
{
    return type == PNG_COLOR_TYPE_RGB ? 3 : type == PNG_COLOR_TYPE_RGB_ALPHA ? 4 : type == PNG_COLOR_TYPE_GRAY_ALPHA ? 2 : 1;
}

PngPlan PlanPng(std::mt19937 &r)
{
    static const int kFormats[][2] = {{0, 1}, {0, 2}, {0, 4}, {0, 8}, {0, 16}, {2, 8}, {2, 16}, {3, 1},
                                      {3, 2}, {3, 4}, {3, 8}, {4, 8}, {4, 16}, {6, 8}, {6, 16}};
    PngPlan plan{};
    const auto &format = kFormats[Roll(r, static_cast<uint32_t>(std::size(kFormats)))];
    plan.type = format[0];
    plan.depth = format[1];
    plan.width = 1 + Roll(r, 70);
    plan.height = 1 + Roll(r, 50);
    plan.interlaced = Roll(r, 2) != 0;
    plan.filters = Roll(r, 3) ? static_cast<int>(1 + Roll(r, 31)) << 3 : -1;
    plan.level = Roll(r, 4) ? static_cast<int>(Roll(r, 10)) : -1;
    plan.strategy = Roll(r, 3) ? -1 : static_cast<int>(Roll(r, 3));
    plan.windowBits = Roll(r, 3) ? -1 : 9 + static_cast<int>(Roll(r, 7));
    plan.memoryLevel = Roll(r, 3) ? -1 : 1 + static_cast<int>(Roll(r, 9));
    plan.chunks = r();
    plan.samples = Samples(r, (plan.width * static_cast<uint32_t>(PngChannels(plan.type) * plan.depth) + 7) / 8 * plan.height);
    for (uint32_t i = Roll(r, 3000); i > 0; --i) plan.text.push_back(static_cast<uint8_t>('a' + Roll(r, 1 + i % 26)));
    for (uint32_t &value : plan.values) value = r();
    return plan;
}

// The library's compression settings, as their setters fill them in.
void SetCompression(png_structp png, const PngPlan &plan)
{
    if (plan.filters >= 0) png->do_filter = static_cast<png_byte>(plan.filters);
    if (plan.level >= 0) {
        png->flags |= PNG_FLAG_ZLIB_CUSTOM_LEVEL;
        png->zlib_level = plan.level;
    }
    if (plan.strategy >= 0) {
        png->flags |= PNG_FLAG_ZLIB_CUSTOM_STRATEGY;
        png->zlib_strategy = plan.strategy;
    }
    if (plan.windowBits >= 0) {
        png->flags |= PNG_FLAG_ZLIB_CUSTOM_WINDOW_BITS;
        png->zlib_window_bits = plan.windowBits;
    }
    if (plan.memoryLevel >= 0) {
        png->flags |= PNG_FLAG_ZLIB_CUSTOM_MEM_LEVEL;
        png->zlib_mem_level = plan.memoryLevel;
    }
}

// What the ancillary chunks of one file point to.
struct PngExtras {
    png_color palette[256];
    png_byte transparent[256];
    png_uint_16 histogram[256];
    png_color_16 colour;
    Bytes text;
    png_text texts[2];
    char title[6] = "Title", comment[8] = "Comment";
};

// The ancillary chunks: through the calls the image has, or as their setters fill the info in.
void SetChunks(png_structp png, png_infop info, const PngPlan &plan, PngExtras &extras)
{
    const uint32_t *const v = plan.values;
    for (uint32_t i = 0; i < 256; ++i) {
        extras.palette[i] = {static_cast<png_byte>(v[0] + i), static_cast<png_byte>(v[1] * i), static_cast<png_byte>(v[2] ^ i)};
        extras.transparent[i] = static_cast<png_byte>(v[3] * i);
        extras.histogram[i] = static_cast<png_uint_16>(v[4] * i);
    }
    const bool indexed = plan.type == PNG_COLOR_TYPE_PALETTE;
    const int entries = plan.depth < 8 ? 1 << plan.depth : 200;
    if (indexed || ((plan.type & PNG_COLOR_MASK_COLOR) && (plan.chunks & 1))) {
        info->palette = extras.palette;
        info->num_palette = static_cast<png_uint_16>(indexed ? entries : 7);
        info->valid |= PNG_INFO_PLTE;
    }
    extras.colour = {0, static_cast<png_uint_16>(v[0] & 0xff), static_cast<png_uint_16>(v[1] & 0xff), static_cast<png_uint_16>(v[2] & 0xff),
                     static_cast<png_uint_16>(v[3] & ((1u << plan.depth) - 1))};
    if (plan.chunks & 2) On(&png_set_tRNS)(png, info, extras.transparent, indexed ? 1 + entries / 2 : 1, &extras.colour);
    if (plan.chunks & 4) On(&png_set_pHYs)(png, info, v[4] >> 1, v[5] >> 1, 1);
    if (plan.chunks & 8) {
        info->gamma = (plan.chunks & 0x400) ? 0.45455f : static_cast<float>(v[6] % 1000) / 500.0f; // sRGB's with an sRGB chunk
        info->valid |= PNG_INFO_gAMA;
    }
    if (plan.chunks & 0x10) {
        info->background = extras.colour;
        info->valid |= PNG_INFO_bKGD;
    }
    if (plan.chunks & 0x20) {
        info->mod_time = {static_cast<png_uint_16>(2004 + v[7] % 9), static_cast<png_byte>(1 + v[6] % 12), 14, 13, 12, 11};
        info->valid |= PNG_INFO_tIME;
    }
    if (plan.chunks & 0x40) {
        info->x_offset = v[4] >> 1;
        info->y_offset = v[5] >> 1;
        info->offset_unit_type = 0;
        info->valid |= PNG_INFO_oFFs;
    }
    if (plan.chunks & 0x80) {
        info->x_white = 0.3127f;
        info->y_white = 0.329f;
        info->x_red = 0.64f;
        info->y_red = 0.33f;
        info->x_green = 0.3f;
        info->y_green = 0.6f;
        info->x_blue = 0.15f;
        info->y_blue = 0.06f;
        info->valid |= PNG_INFO_cHRM;
    }
    if ((plan.chunks & 0x100) && indexed) {
        info->hist = extras.histogram;
        info->valid |= PNG_INFO_hIST;
    }
    if (plan.chunks & 0x200) {
        info->sig_bit = {1, 1, 1, 1, 1};
        info->valid |= PNG_INFO_sBIT;
    }
    if (plan.chunks & 0x400) {
        info->srgb_intent = static_cast<png_byte>(v[7] % 4);
        info->valid |= PNG_INFO_sRGB;
    }
    if (plan.chunks & 0x800) {
        extras.text = plan.text;
        extras.text.push_back(0);
        const auto text = reinterpret_cast<png_charp>(extras.text.data());
        extras.texts[0] = {PNG_TEXT_COMPRESSION_NONE, extras.title, text, std::min<png_size_t>(plan.text.size(), 90)};
        extras.texts[1] = {PNG_TEXT_COMPRESSION_zTXt, extras.comment, text, plan.text.size()};
        info->text = extras.texts;
        info->num_text = info->max_text = 2;
    }
}

void WritePng(const PngPlan &plan, Bytes &out)
{
    PngFile file;
    PngExtras extras;
    Bytes samples = plan.samples;
    std::vector<png_bytep> rows;
    png_structp volatile made = nullptr; // read again after a longjmp
    png_infop volatile madeInfo = nullptr;
    if (setjmp(gFailed) == 0) {
        const png_structp png = On(&png_create_write_struct_2)(PNG_LIBPNG_VER_STRING, nullptr, &PngFailed, &PngWarned, nullptr, &PngAllocate, &PngFree);
        made = png;
        const png_infop info = On(&png_create_info_struct)(png);
        madeInfo = info;
        On(&png_set_write_fn)(png, &file, &PngWrite, &PngFlush);
        info->width = plan.width;
        info->height = plan.height;
        info->color_type = static_cast<png_byte>(plan.type);
        info->bit_depth = static_cast<png_byte>(plan.depth);
        info->interlace_type = plan.interlaced;
        info->channels = static_cast<png_byte>(PngChannels(plan.type));
        info->pixel_depth = static_cast<png_byte>(info->channels * plan.depth);
        SetCompression(png, plan);
        SetChunks(png, info, plan, extras);
        On(&png_write_info)(png, info);
        const size_t rowBytes = samples.size() / plan.height;
        for (png_uint_32 y = 0; y < plan.height; ++y) rows.push_back(samples.data() + rowBytes * y);
        On(&png_write_image)(png, rows.data());
        On(&png_write_end)(png, info);
        Log("written");
    }
    png_structp png = made;
    png_infop info = madeInfo;
    if (info) { // the test's, not the library's to free
        info->text = nullptr;
        info->num_text = info->max_text = 0;
        info->palette = nullptr;
    }
    if (png) On(&png_destroy_write_struct)(&png, &info);
    LogKept();
    out = file.data;
}

// Everything the library read before the pixels.
void LogInfo(png_structp png, png_infop info)
{
    Log("%lux%lu, type %d depth %d interlaced %d, valid %lx, palette of %d, %d transparent, row %lu", info->width, info->height,
        info->color_type, info->bit_depth, info->interlace_type, info->valid, info->num_palette, info->num_trans, info->rowbytes);
    if (info->valid & PNG_INFO_PLTE)
        for (int i = 0; i < info->num_palette; ++i) Log(" %d %d %d", info->palette[i].red, info->palette[i].green, info->palette[i].blue);
    if (info->valid & PNG_INFO_hIST)
        for (int i = 0; i < info->num_palette; ++i) Log(" used %d", info->hist[i]);
    if (info->valid & PNG_INFO_gAMA) Log(" gamma %a", info->gamma);
    if (info->valid & PNG_INFO_cHRM)
        Log(" white %a %a, red %a %a, green %a %a, blue %a %a", info->x_white, info->y_white, info->x_red, info->y_red, info->x_green, info->y_green,
            info->x_blue, info->y_blue);
    if (info->valid & PNG_INFO_bKGD)
        Log(" background %d %d %d %d", info->background.red, info->background.green, info->background.blue, info->background.gray);
    if (info->valid & PNG_INFO_tIME)
        Log(" time %d %d %d %d", info->mod_time.year, info->mod_time.month, info->mod_time.day, info->mod_time.second);
    if (info->valid & PNG_INFO_oFFs) Log(" offset %lu %lu %d", info->x_offset, info->y_offset, info->offset_unit_type);
    if (info->valid & PNG_INFO_sBIT) Log(" bits %d %d %d", info->sig_bit.red, info->sig_bit.gray, info->sig_bit.alpha);
    if (info->valid & PNG_INFO_sRGB) Log(" intent %d", info->srgb_intent);
    Log(" %lu pixels a metre", On(&png_get_x_pixels_per_meter)(png, info));
    png_textp texts = nullptr;
    int count = 0;
    const int answered = static_cast<int>(On(&png_get_text)(png, info, &texts, &count));
    Log(" texts: %d, %d", answered, count);
    for (int i = 0; i < answered; ++i) Log(" %s (%d): %.500s", texts[i].key, texts[i].compression, texts[i].text);
    png_bytep transparent = nullptr;
    png_color_16p values = nullptr;
    count = 0;
    Log(" transparency: %lx, %d", On(&png_get_tRNS)(png, info, &transparent, &count, &values), count);
    for (int i = 0; transparent && i < count; ++i) Log(" %d", transparent[i]);
}

void ReadPng(const Bytes &data, uint32_t transformations, Bytes &pixels)
{
    PngFile file{data};
    png_structp volatile made = nullptr; // read again after a longjmp
    png_infop volatile madeInfo = nullptr;
    std::vector<png_bytep> rows;
    Bytes signature = data;
    signature.resize(8);
    Log("signature %d, its half %d", On(&png_check_sig)(signature.data(), 8), On(&png_check_sig)(signature.data(), 4));
    if (setjmp(gFailed) == 0) {
        const png_structp png = On(&png_create_read_struct_2)(PNG_LIBPNG_VER_STRING, nullptr, &PngFailed, &PngWarned, nullptr, &PngAllocate, &PngFree);
        made = png;
        const png_infop info = On(&png_create_info_struct)(png);
        madeInfo = info;
        On(&png_set_read_fn)(png, &file, &PngRead);
        On(&png_read_info)(png, info);
        LogInfo(png, info);
        if (info->width > kLargestSide || info->height > kLargestSide) longjmp(gFailed, 1);
        if (transformations & 1) On(&png_set_strip_16)(png);
        if ((transformations & 2) || info->bit_depth < 8) On(&png_set_packing)(png);
        if ((transformations & 4) && info->bit_depth >= 8 && !(info->color_type & PNG_COLOR_MASK_COLOR)) On(&png_set_gray_to_rgb)(png);
        On(&png_read_update_info)(png, info);
        Log("now type %d depth %d, row %lu", info->color_type, info->bit_depth, info->rowbytes);
        pixels.assign(static_cast<size_t>(info->rowbytes) * info->height, 0);
        for (png_uint_32 y = 0; y < info->height; ++y) rows.push_back(pixels.data() + static_cast<size_t>(info->rowbytes) * y);
        On(&png_read_image)(png, rows.data());
        Log("read");
    }
    png_structp png = made;
    png_infop info = madeInfo;
    if (png) On(&png_destroy_read_struct)(&png, &info, nullptr);
    LogKept();
    Log("position %zu", file.at);
}

bool Logged(const char *line)
{
    return std::find(gLog.begin(), gLog.end(), line) != gLog.end();
}

} // namespace

DIFF_TEST(GimexLibraries_Jpeg, 0x88db6b)
{
    int written = 0, read = 0;
    for (uint32_t seed = 0; seed < 1500 && ctx.failures.size() < 10; ++seed) {
        std::mt19937 r(seed * 7919u + 6);
        ctx.Mark("write");
        const JpegPlan plan = PlanJpeg(r);
        Bytes file = Compare(ctx, "JPEG written", seed, [&](Bytes &out) { WriteJpeg(plan, out); }).bytes;
        written += Logged("written");
        for (int again = 0; again < 3; ++again) {
            const JpegReadPlan how = PlanJpegRead(r);
            if (again == 2) Damage(r, file, Roll(r, 4) ? file.size() / 3 : 2);
            ctx.Mark("read");
            Compare(ctx, "JPEG read", seed, [&](Bytes &pixels) { ReadJpeg(file, how, pixels); });
            read += Logged("finished 1");
        }
    }
    if (written < 1000) ctx.Fail("only %d JPEG files written", written);
    if (read < 2000) ctx.Fail("only %d JPEG files read to the end", read);
    FailUnused(ctx, "Jpeg6a_");
}

DIFF_TEST(GimexLibraries_Png, 0x88eee2)
{
    int written = 0, read = 0;
    for (uint32_t seed = 0; seed < 2000 && ctx.failures.size() < 10; ++seed) {
        std::mt19937 r(seed * 7919u + 105);
        ctx.Mark("write");
        const PngPlan plan = PlanPng(r);
        Bytes file = Compare(ctx, "PNG written", seed, [&](Bytes &out) { WritePng(plan, out); }).bytes;
        written += Logged("written");
        for (int again = 0; again < 2; ++again) {
            const uint32_t transformations = r();
            if (again == 1) Damage(r, file, Roll(r, 2) ? 33 : 0);
            ctx.Mark("read");
            Compare(ctx, "PNG read", seed, [&](Bytes &pixels) { ReadPng(file, transformations, pixels); });
            read += Logged("read");
        }
    }
    if (written < 1900) ctx.Fail("only %d PNG files written", written);
    if (read < 1900) ctx.Fail("only %d PNG files read to the end", read);
    FailUnused(ctx, "Png105_");
}
