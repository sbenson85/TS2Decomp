#pragma once
// Cheat help texts whose sentences are ours (DEVIATION(prose)): what a test still compares of one is its syntax, as
// CheatOptionSpec (or a cheat's own GetDescription) lays it out, and that there is a text.
#include <string>

namespace prose {

// `text` without the sentences: the command's name ("name, ..."), the option syntax lines, or the HTML form's <b> and <i>
// spans.
inline std::string Skeleton(const char *text)
{
    if (!text) return "null";
    const std::string s(text);
    if (s.empty()) return "empty";
    std::string out;
    if (s.find("<tr>") != std::string::npos) { // the HTML form: the syntax is in <b> and <i>
        for (size_t at = 0; at < s.size(); ++at) {
            for (const char *tag : {"b", "i"}) {
                const std::string open = std::string("<") + tag + ">", close = std::string("</") + tag + ">";
                if (s.compare(at, open.size(), open) != 0) continue;
                const size_t end = s.find(close, at);
                if (end == std::string::npos) continue;
                out += s.substr(at, end + close.size() - at);
                at = end + close.size() - 1;
                break;
            }
        }
        return "html " + out;
    }
    if (s.find("\n    Options:\n") == std::string::npos) { // "name, description"
        const size_t comma = s.find(", ");
        return comma == std::string::npos ? "text" : s.substr(0, comma + 2) + "text";
    }
    bool first = true, options = false;
    for (size_t at = 0; at < s.size();) {
        size_t end = s.find('\n', at);
        if (end == std::string::npos) end = s.size();
        const std::string line = s.substr(at, end - at);
        at = end + 1;
        if (line == "    Options:") options = true;
        // Before "Options:" only the first line is syntax; after it, everything but the eight-space help lines.
        if (first || (options && line.compare(0, 8, "        ") != 0)) out += line + "\n";
        first = false;
    }
    return out;
}

} // namespace prose
