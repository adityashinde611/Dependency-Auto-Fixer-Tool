#pragma once

#include <string>
#include <vector>
#include <optional>
#include <regex>

namespace dep_fixer {

enum class ErrorKind {
    UNKNOWN,
    MISSING_HEADER,         // fatal error: 'foo/bar.h' file not found
    MISSING_LIBRARY,        // cannot find -lfoo
    UNDEFINED_REFERENCE,    // undefined reference to `foo'
    MISSING_PKG,            // pkg-config package not found
    LINKER_SCRIPT_MISSING,  // cannot open linker script file
    INCOMPATIBLE_LIB,       // incompatible library version
};

struct BuildError {
    ErrorKind       kind{ErrorKind::UNKNOWN};
    std::string     raw;            // original compiler/linker output line
    std::string     symbol;         // missing symbol / header / lib name
    std::string     file;           // source file involved (if known)
    int             lineNumber{0};
    std::string     suggestedFix;   // human-readable fix suggestion

    bool isActionable() const { return kind != ErrorKind::UNKNOWN; }
};

using BuildErrors = std::vector<BuildError>;

// ── Error parser ────────────────────────────────────────────────────────────

class ErrorParser {
public:
    ErrorParser();

    /// Parse a block of compiler / linker output and return structured errors.
    BuildErrors parse(const std::string& buildOutput) const;

    /// Parse a single line.
    std::optional<BuildError> parseLine(const std::string& line) const;

private:
    struct Pattern {
        std::regex  re;
        ErrorKind   kind;
        int         symbolGroup;   // regex capture group index for the key symbol
        int         fileGroup;     // 0 = not captured
        int         lineGroup;     // 0 = not captured
    };

    std::vector<Pattern> patterns_;
    void buildPatterns();
};

} // namespace dep_fixer
