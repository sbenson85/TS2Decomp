/* ts2drtrace: a DynamoRIO client that records the indirect calls (and indirect jumps) made by code in one address
 * range: the original image the host maps at kGameBase, which DynamoRIO sees as anonymous memory, not a module.
 * A trial tool (lane 261122d, docs/coverage.md "Indirect calls of the original's own code"); tools/drtrace.ps1 runs the
 * game under it, tools/drcalls.py reads its file.
 *
 * Options (drrun -c ts2drtrace.dll <options> -- app):
 *   -base HEX -size HEX   the range whose instructions are instrumented (the image: base 0xa0000000, SizeOfImage)
 *   -module NAME          instead of -base/-size: a loaded module's range ("main" = the app exe), for tests
 *   -out PATH             directory for ts2drtrace-<pid>.txt (default: the app exe's directory)
 *   -interval SEC         rewrite the file every SEC seconds (default 10; 0 = only at exit), so a crash or a
 *                         Stop-Process -Force (no exit event) keeps the run up to the last write
 *   -nojumps              calls only (default: indirect jumps too, except jump tables)
 *
 * What is instrumented: every indirect call (call reg, call [mem]) and indirect jump (jmp reg, jmp [mem]) whose
 * instruction lies in the range, except jumps through a table (memory operand with an index register and no base:
 * MSVC's switch tables). Returns are not. Each execution makes a clean call (dr_insert_mbr_instrumentation) that counts
 * (site, target) in a lock-free open-addressing table shared by all threads: the key is inserted with a 64-bit
 * compare-exchange, counts are atomic adds. A torn read of a key being inserted by another thread can make a probe
 * skip it and insert a duplicate; the writer merges duplicates.
 *
 * File: header lines, then one line per (site, target):
 *   I|J <site rva> <kind> <disp> <target> <count>
 * I = call, J = jump. kind: reg (call reg), mem (call [base+disp]), memx (call [base+index*s+disp]), abs (call [addr]:
 * import thunks; disp is then the address, as an rva when in the range). disp: hex, "-" for reg. target: an rva in the
 * range, H<offset> in the app exe (our host), M<module>+<offset> in another module, ?<address> elsewhere.
 * No message boxes, ever: the game may run quiet while the user works.
 */
#include "dr_api.h"
#include <intrin.h>

#define TABLE_BITS 20 /* 1M (site, target) pairs, 16 MB */
#define TABLE_SIZE (1u << TABLE_BITS)
#define SITE_BITS 18 /* 256K instrumented sites */
#define SITE_SIZE (1u << SITE_BITS)

typedef struct {
    volatile __int64 key; /* (site << 32) | target; 0 = empty */
    volatile int count;
    int pad;
} pair_t;

enum { KIND_REG, KIND_MEM, KIND_MEMX, KIND_ABS };
static const char *const kind_names[] = { "reg", "mem", "memx", "abs" };

typedef struct {
    app_pc site; /* 0 = empty */
    unsigned char kind, jump;
    int disp;
} site_t;

static app_pc range_start, range_end;
static app_pc host_start, host_end;
static char host_name[64];
static char out_path[512];
static int interval_s = 10;
static bool with_jumps = true;
static pair_t *pairs;
static site_t *sites;
static void *site_lock, *write_lock;
static volatile int overflow, sites_used, site_overflow, dumps;
static uint64 start_ms;
static volatile bool exiting;

static unsigned
hash32(unsigned x)
{
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    x ^= x >> 16;
    return x;
}

static void maybe_write(void);

static void
count_pair(app_pc site, app_pc target)
{
    __int64 key = ((__int64)(unsigned)(ptr_uint_t)site << 32) | (unsigned)(ptr_uint_t)target;
    unsigned i = hash32((unsigned)(ptr_uint_t)site * 31u + (unsigned)(ptr_uint_t)target) & (TABLE_SIZE - 1);
    unsigned probes;
    for (probes = 0; probes < 64; probes++, i = (i + 1) & (TABLE_SIZE - 1)) {
        __int64 k = pairs[i].key;
        if (k == 0) {
            k = _InterlockedCompareExchange64(&pairs[i].key, key, 0);
            if (k == 0)
                k = key;
        }
        if (k == key) {
            if ((_InterlockedIncrement((volatile long *)&pairs[i].count) & 0x3fff) == 0)
                maybe_write(); /* every 16K calls of one pair: is a periodic write due? */
            return;
        }
    }
    _InterlockedIncrement((volatile long *)&overflow);
}

/* The clean call: dr_insert_mbr_instrumentation passes the instruction's address and its target. */
static void
at_indirect(app_pc site, app_pc target)
{
    count_pair(site, target);
}

static site_t *
find_site(app_pc site, bool add)
{
    unsigned i = hash32((unsigned)(ptr_uint_t)site) & (SITE_SIZE - 1);
    unsigned probes;
    for (probes = 0; probes < SITE_SIZE; probes++, i = (i + 1) & (SITE_SIZE - 1)) {
        if (sites[i].site == site)
            return &sites[i];
        if (sites[i].site == NULL) {
            if (!add)
                return NULL;
            sites[i].site = site;
            sites_used++;
            return &sites[i];
        }
    }
    return NULL;
}

/* Whether to instrument an indirect branch, and its shape (kind, displacement). */
static bool
classify(instr_t *instr, site_t *out)
{
    opnd_t t = instr_get_target(instr);
    if (opnd_is_reg(t)) {
        out->kind = KIND_REG;
        out->disp = 0;
        return true;
    }
    if (opnd_is_base_disp(t)) {
        reg_id_t base = opnd_get_base(t), index = opnd_get_index(t);
        out->disp = opnd_get_disp(t);
        if (base == DR_REG_NULL && index == DR_REG_NULL)
            out->kind = KIND_ABS;
        else if (base == DR_REG_NULL)
            return !out->jump; /* [index*s+table]: a jump table when jumped through; a call is kept */
        else
            out->kind = index == DR_REG_NULL ? KIND_MEM : KIND_MEMX;
        return true;
    }
    if (opnd_is_abs_addr(t)) {
        out->kind = KIND_ABS;
        out->disp = (int)(ptr_int_t)opnd_get_addr(t);
        return true;
    }
    return false; /* far/other forms: none expected in the image */
}

static dr_emit_flags_t
event_bb(void *drcontext, void *tag, instrlist_t *bb, bool for_trace, bool translating)
{
    instr_t *instr, *next;
    for (instr = instrlist_first(bb); instr != NULL; instr = next) {
        app_pc pc;
        site_t shape;
        next = instr_get_next(instr);
        if (!instr_is_app(instr))
            continue;
        pc = instr_get_app_pc(instr);
        if (pc < range_start || pc >= range_end)
            continue;
        if (instr_is_call_indirect(instr))
            shape.jump = 0;
        else if (with_jumps && instr_is_mbr(instr) && !instr_is_return(instr))
            shape.jump = 1;
        else
            continue;
        if (!classify(instr, &shape))
            continue;
        if (!translating) {
            site_t *s;
            dr_mutex_lock(site_lock);
            s = find_site(pc, true);
            if (s != NULL) {
                s->kind = shape.kind;
                s->jump = shape.jump;
                s->disp = shape.disp;
            } else {
                site_overflow++;
            }
            dr_mutex_unlock(site_lock);
            maybe_write();
        }
        dr_insert_mbr_instrumentation(drcontext, bb, instr, (void *)at_indirect, SPILL_SLOT_1);
    }
    return DR_EMIT_DEFAULT;
}

/* ---- writing the file ---- */

typedef struct {
    __int64 key;
    unsigned count;
} row_t;

static void
sort_rows(row_t *r, unsigned n) /* heap sort by key: no CRT in a DR client */
{
    unsigned start, end, root, child;
    row_t tmp;
    if (n < 2)
        return;
    for (start = n / 2; start-- > 0;) {
        for (root = start; (child = 2 * root + 1) < n; root = child) {
            if (child + 1 < n && r[child + 1].key > r[child].key)
                child++;
            if (r[root].key >= r[child].key)
                break;
            tmp = r[root], r[root] = r[child], r[child] = tmp;
        }
    }
    for (end = n - 1; end > 0; end--) {
        tmp = r[0], r[0] = r[end], r[end] = tmp;
        for (root = 0; (child = 2 * root + 1) < end; root = child) {
            if (child + 1 < end && r[child + 1].key > r[child].key)
                child++;
            if (r[root].key >= r[child].key)
                break;
            tmp = r[root], r[root] = r[child], r[child] = tmp;
        }
    }
}

static void
format_addr(char *buf, size_t size, app_pc a)
{
    module_data_t *m;
    if (a >= range_start && a < range_end) {
        dr_snprintf(buf, size, "%x", (unsigned)(a - range_start));
        return;
    }
    if (a >= host_start && a < host_end) {
        dr_snprintf(buf, size, "H%x", (unsigned)(a - host_start));
        return;
    }
    m = dr_lookup_module(a);
    if (m != NULL) {
        const char *name = dr_module_preferred_name(m);
        dr_snprintf(buf, size, "M%s+%x", name != NULL ? name : "unnamed", (unsigned)(a - m->start));
        dr_free_module_data(m);
        return;
    }
    dr_snprintf(buf, size, "?%08x", (unsigned)(ptr_uint_t)a);
}

static void
write_file_locked(const char *why)
{
    char tmp[600], line[256], target[96], disp[32];
    unsigned i, n = 0, out = 0;
    row_t *rows;
    file_t f;
    rows = (row_t *)dr_global_alloc(sizeof(row_t) * TABLE_SIZE);
    for (i = 0; i < TABLE_SIZE; i++) {
        __int64 k = pairs[i].key;
        if (k != 0 && (unsigned)(k >> 32) != 0) {
            rows[n].key = k;
            rows[n].count = (unsigned)pairs[i].count;
            n++;
        }
    }
    sort_rows(rows, n);
    for (i = 0; i < n; i++) { /* merge duplicates (see the top comment) */
        if (out > 0 && rows[out - 1].key == rows[i].key)
            rows[out - 1].count += rows[i].count;
        else
            rows[out++] = rows[i];
    }
    dr_snprintf(tmp, sizeof(tmp), "%s.tmp", out_path);
    f = dr_open_file(tmp, DR_FILE_WRITE_OVERWRITE);
    if (f != INVALID_FILE) {
        dumps++;
        dr_fprintf(f, "# ts2drtrace 1 (tools/drtrace/drtrace.c; tools/drcalls.py reads it)\n");
        dr_fprintf(f, "range %08x %x\n", (unsigned)(ptr_uint_t)range_start, (unsigned)(range_end - range_start));
        dr_fprintf(f, "dynamorio built against %d.%d\n", _USES_DR_VERSION_ / 100, _USES_DR_VERSION_ % 100);
        dr_fprintf(f, "pid %d\n", (int)dr_get_process_id());
        dr_fprintf(f, "host %08x %x %s\n", (unsigned)(ptr_uint_t)host_start, (unsigned)(host_end - host_start),
                   host_name);
        dr_fprintf(f, "written %s, %u ms after start, write %d\n", why, (unsigned)(dr_get_milliseconds() - start_ms),
                   dumps);
        dr_fprintf(f, "sites %d instrumented, %d not recorded (site table full)\n", sites_used, site_overflow);
        dr_fprintf(f, "pairs %u, %d calls not counted (pair table full)\n", out, overflow);
        for (i = 0; i < out; i++) {
            app_pc site = (app_pc)(ptr_uint_t)(unsigned)(rows[i].key >> 32);
            app_pc to = (app_pc)(ptr_uint_t)(unsigned)rows[i].key;
            site_t *s;
            dr_mutex_lock(site_lock);
            s = find_site(site, false);
            dr_mutex_unlock(site_lock);
            format_addr(target, sizeof(target), to);
            if (s == NULL || s->kind == KIND_REG)
                dr_snprintf(disp, sizeof(disp), "-");
            else if (s->kind == KIND_ABS && (app_pc)(ptr_int_t)s->disp >= range_start &&
                     (app_pc)(ptr_int_t)s->disp < range_end)
                dr_snprintf(disp, sizeof(disp), "%x", (unsigned)((app_pc)(ptr_int_t)s->disp - range_start));
            else
                dr_snprintf(disp, sizeof(disp), "%x", (unsigned)s->disp);
            dr_snprintf(line, sizeof(line), "%c %x %s %s %s %u\n", s != NULL && s->jump ? 'J' : 'I',
                        (unsigned)(site - range_start), s != NULL ? kind_names[s->kind] : "?", disp, target,
                        rows[i].count);
            dr_write_file(f, line, strlen(line));
        }
        dr_fprintf(f, "end\n");
        dr_close_file(f);
        dr_rename_file(tmp, out_path, true);
    }
    dr_global_free(rows, sizeof(row_t) * TABLE_SIZE);
}

/* Periodic writes happen on application threads, from the counting path (every 16K calls of a pair), new blocks and
 * thread starts and ends: a client thread (dr_create_client_thread) crashes inside DynamoRIO 11.3 on this Windows
 * build (11:30 trial, notes/feedback/261122d.md). The thread whose check finds a write due does it, the others go on. */
static volatile uint64 next_write_ms;

static void
maybe_write(void)
{
    uint64 now;
    if (interval_s <= 0 || exiting)
        return;
    now = dr_get_milliseconds();
    if (now < next_write_ms || !dr_mutex_trylock(write_lock))
        return;
    if (now >= next_write_ms) {
        next_write_ms = now + (uint64)interval_s * 1000;
        write_file_locked("periodically");
    }
    dr_mutex_unlock(write_lock);
}

static void
event_thread(void *drcontext)
{
    maybe_write();
}

static void
event_exit(void)
{
    exiting = true;
    dr_mutex_lock(write_lock);
    write_file_locked("at exit");
    dr_mutex_unlock(write_lock);
    dr_mutex_destroy(site_lock);
    dr_mutex_destroy(write_lock);
}

static unsigned
parse_hex(const char *s)
{
    unsigned v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2;
    for (; *s; s++) {
        int d = *s >= '0' && *s <= '9' ? *s - '0'
            : *s >= 'a' && *s <= 'f'   ? *s - 'a' + 10
            : *s >= 'A' && *s <= 'F'   ? *s - 'A' + 10
                                       : -1;
        if (d < 0)
            break;
        v = v * 16 + (unsigned)d;
    }
    return v;
}

static int
parse_dec(const char *s)
{
    int v = 0;
    for (; *s >= '0' && *s <= '9'; s++)
        v = v * 10 + (*s - '0');
    return v;
}

DR_EXPORT void
dr_client_main(client_id_t id, int argc, const char *argv[])
{
    const char *module = NULL, *out_dir = NULL;
    unsigned base = 0, size = 0;
    module_data_t *main_module;
    int i;
    dr_set_client_name("ts2drtrace (TS2Reimpl indirect-call trace)", "");
    for (i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (strcmp(a, "-nojumps") == 0)
            with_jumps = false;
        else if (v == NULL)
            break;
        else if (strcmp(a, "-base") == 0)
            base = parse_hex(v), i++;
        else if (strcmp(a, "-size") == 0)
            size = parse_hex(v), i++;
        else if (strcmp(a, "-module") == 0)
            module = v, i++;
        else if (strcmp(a, "-out") == 0)
            out_dir = v, i++;
        else if (strcmp(a, "-interval") == 0)
            interval_s = parse_dec(v), i++;
    }
    main_module = dr_get_main_module();
    if (main_module != NULL) {
        const char *name = dr_module_preferred_name(main_module);
        host_start = main_module->start;
        host_end = main_module->end;
        dr_snprintf(host_name, sizeof(host_name), "%s", name != NULL ? name : "?");
    }
    if (module != NULL) {
        module_data_t *m = strcmp(module, "main") == 0 ? dr_get_main_module() : dr_lookup_module_by_name(module);
        if (m == NULL) {
            dr_fprintf(STDERR, "ts2drtrace: module %s not loaded\n", module);
            dr_abort();
        }
        range_start = m->start;
        range_end = m->end;
        dr_free_module_data(m);
    } else {
        range_start = (app_pc)(ptr_uint_t)base;
        range_end = range_start + size;
    }
    if (range_end <= range_start) {
        dr_fprintf(STDERR, "ts2drtrace: no range (-base HEX -size HEX, or -module NAME)\n");
        dr_abort();
    }
    if (out_dir == NULL && main_module != NULL) {
        const char *full = main_module->full_path, *slash = NULL, *p;
        for (p = full; p != NULL && *p; p++)
            if (*p == '\\' || *p == '/')
                slash = p;
        if (slash != NULL)
            dr_snprintf(out_path, sizeof(out_path), "%.*s\\ts2drtrace-%d.txt", (int)(slash - full), full,
                        (int)dr_get_process_id());
    } else if (out_dir != NULL) {
        dr_snprintf(out_path, sizeof(out_path), "%s\\ts2drtrace-%d.txt", out_dir, (int)dr_get_process_id());
    }
    if (out_path[0] == 0)
        dr_snprintf(out_path, sizeof(out_path), "ts2drtrace-%d.txt", (int)dr_get_process_id());
    out_path[sizeof(out_path) - 1] = 0;
    if (main_module != NULL)
        dr_free_module_data(main_module);

    pairs = (pair_t *)dr_raw_mem_alloc(sizeof(pair_t) * TABLE_SIZE, DR_MEMPROT_READ | DR_MEMPROT_WRITE, NULL);
    sites = (site_t *)dr_raw_mem_alloc(sizeof(site_t) * SITE_SIZE, DR_MEMPROT_READ | DR_MEMPROT_WRITE, NULL);
    if (pairs == NULL || sites == NULL) {
        dr_fprintf(STDERR, "ts2drtrace: out of memory\n");
        dr_abort();
    }
    memset((void *)pairs, 0, sizeof(pair_t) * TABLE_SIZE);
    memset(sites, 0, sizeof(site_t) * SITE_SIZE);
    site_lock = dr_mutex_create();
    write_lock = dr_mutex_create();
    start_ms = dr_get_milliseconds();
    dr_register_bb_event(event_bb);
    dr_register_exit_event(event_exit);
    next_write_ms = start_ms + (uint64)interval_s * 1000;
    dr_register_thread_init_event(event_thread);
    dr_register_thread_exit_event(event_thread);
    dr_log(NULL, DR_LOG_ALL, 1, "ts2drtrace: range %p-%p, file %s\n", range_start, range_end, out_path);
}
