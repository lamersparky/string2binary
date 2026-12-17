#include <cstdlib>
#include <csignal>
#include <exception>
#include <iostream>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <unistd.h>

namespace {
constexpr std::string_view kProgramName = "string2binary";
constexpr std::string_view kVersion = "1.0.0";
constexpr std::size_t kMaxInputBytes = 64U * 1024U;

enum class ReadResult { line, end_of_input, too_long, read_error };

struct Options {
    bool no_color = false;
    bool has_text = false;
    std::string text;
};

struct TerminalStyle {
    bool decorated = false;
    bool color = false;
};

void print_help(std::ostream& out) {
    out << "Usage: string2binary [OPTIONS] [STRING]\n"
        << "       string2binary --text STRING [--no-color]\n"
        << "       string2binary [--no-color]  (read one line from stdin)\n\n"
        << "Convert a string into the binary representation of its UTF-8/input bytes.\n"
        << "Each byte is displayed as exactly eight bits, separated by spaces.\n\n"
        << "Options:\n"
        << "  --text STRING   Convert STRING (useful when it begins with a dash).\n"
        << "  --no-color      Disable ANSI color output.\n"
        << "  --help          Show this help and exit.\n"
        << "  --version       Show program name and version, then exit.\n"
        << "  --              End option parsing; the next argument is the string.\n\n"
        << "Interactive mode starts when run with no arguments in a terminal.\n"
        << "Enter a line to convert; enter 'quit' or 'exit' to leave. Ctrl+D also\n"
        << "ends the session. Input is limited to " << kMaxInputBytes << " bytes.\n"
        << "Non-ASCII text is converted byte-by-byte using its input encoding;\n"
        << "for UTF-8 text, this means the UTF-8 bytes, not Unicode code points.\n";
}

void print_version(std::ostream& out) {
    out << kProgramName << ' ' << kVersion << '\n';
}

bool parse_options(int argc, char* argv[], Options& options, std::string& error,
                   bool& show_help, bool& show_version) {
    bool end_options = false;
    bool have_positional = false;
    std::string positional;

    for (int i = 1; i < argc; ++i) {
        const std::string argument(argv[i]);
        if (!end_options && argument == "--help") {
            show_help = true;
            return true;
        }
        if (!end_options && argument == "--version") {
            show_version = true;
            return true;
        }
        if (!end_options && argument == "--") {
            end_options = true;
            continue;
        }
        if (!end_options && argument == "--no-color") {
            options.no_color = true;
            continue;
        }
        if (!end_options && argument == "--text") {
            if (options.has_text) {
                error = "--text may be specified only once";
                return false;
            }
            if (i + 1 >= argc) {
                error = "--text requires a STRING argument";
                return false;
            }
            options.text = argv[++i];
            options.has_text = true;
            continue;
        }
        if (!end_options && argument.size() > 1U && argument[0] == '-') {
            error = "unknown option: " + argument;
            return false;
        }
        if (have_positional) {
            error = "only one STRING argument is accepted; quote strings containing spaces";
            return false;
        }
        positional = argument;
        have_positional = true;
    }

    if (options.has_text && have_positional) {
        error = "provide STRING either positionally or with --text, not both";
        return false;
    }
    if (have_positional) {
        options.text = std::move(positional);
        options.has_text = true;
    }
    if (options.has_text && options.text.size() > kMaxInputBytes) {
        error = "input exceeds the " + std::to_string(kMaxInputBytes) + "-byte limit";
        return false;
    }
    return true;
}

ReadResult read_bounded_line(std::istream& input, std::string& line) {
    line.clear();
    char character = '\0';
    while (input.get(character)) {
        if (character == '\n') {
            return ReadResult::line;
        }
        if (line.size() == kMaxInputBytes) {
            while (input.get(character) && character != '\n') {
                // Drain the rejected line so an interactive user can retry.
            }
            return (input.bad() || (!input.eof() && input.fail()))
                       ? ReadResult::read_error
                       : ReadResult::too_long;
        }
        line.push_back(character);
    }
    if (input.bad() || (!input.eof() && input.fail())) {
        return ReadResult::read_error;
    }
    if (!line.empty()) {
        return ReadResult::line;
    }
    return ReadResult::end_of_input;
}

TerminalStyle terminal_style(bool no_color) {
    const bool output_is_terminal = ::isatty(STDOUT_FILENO) == 1;
    const bool no_color_environment = std::getenv("NO_COLOR") != nullptr;
    return {output_is_terminal,
            output_is_terminal && !no_color && !no_color_environment};
}

void write_banner(std::ostream& out, bool color) {
    constexpr std::size_t kBannerWidth = 54U;
    const auto write_row = [&out](std::string_view content) {
        out << "║" << content;
        if (content.size() < kBannerWidth) {
            out << std::string(kBannerWidth - content.size(), ' ');
        }
        out << "║\n";
    };

    if (color) out << "\033[1;32m";
    out << "╔";
    for (std::size_t i = 0; i < kBannerWidth; ++i) out << "═";
    out << "╗\n";
    write_row("  STRING2BINARY");
    if (color) out << "\033[1;36m";
    const std::string subtitle = "  MATRIX BYTE CONVERTER // VERSION " + std::string(kVersion);
    write_row(subtitle);
    if (color) out << "\033[1;32m";
    out << "╚";
    for (std::size_t i = 0; i < kBannerWidth; ++i) out << "═";
    out << "╝\n";
    if (color) out << "\033[0m";
}

bool write_conversion(std::ostream& out, std::string_view value,
                      const TerminalStyle& style) {
    if (style.decorated) {
        if (style.color) out << "\033[1;36m";
        out << "\n[ INPUT ACCEPTED ] " << value.size() << " bytes\n";
        if (style.color) out << "\033[1;32m";
        out << "[ BINARY STREAM ]\n";
    }

    if (value.empty()) {
        out << (style.decorated ? "(empty string)" : "");
    } else {
        bool first = true;
        for (const char raw_byte : value) {
            const auto byte = static_cast<unsigned char>(raw_byte);
            if (!first) out << ' ';
            first = false;
            for (int bit = 7; bit >= 0; --bit) {
                out << ((byte >> bit) & 1U);
            }
        }
    }
    out << '\n';

    if (style.decorated) {
        if (style.color) out << "\033[1;36m";
        out << "[ END OF STREAM ]\n";
        if (style.color) out << "\033[0m";
    }
    out.flush();
    return static_cast<bool>(out);
}

int run_interactive(const TerminalStyle& style) {
    write_banner(std::cout, style.color);
    std::cout << "Enter a string to convert. Type 'quit' or 'exit' to leave.\n";
    if (!std::cout) {
        std::cerr << "error: failed to write terminal banner\n";
        return 3;
    }

    for (;;) {
        if (style.color) std::cout << "\033[1;32m";
        std::cout << "MATRIX> ";
        if (style.color) std::cout << "\033[0m";
        std::cout.flush();
        if (!std::cout) {
            std::cerr << "error: failed to write interactive prompt\n";
            return 3;
        }

        std::string line;
        const ReadResult result = read_bounded_line(std::cin, line);
        if (result == ReadResult::end_of_input) {
            std::cout << "\n[ SESSION CLOSED ]\n";
            std::cout.flush();
            return std::cout ? 0 : 3;
        }
        if (result == ReadResult::read_error) {
            std::cerr << "error: failed while reading standard input\n";
            return 3;
        }
        if (result == ReadResult::too_long) {
            std::cerr << "error: input exceeds the " << kMaxInputBytes
                      << "-byte limit; try a shorter line\n";
            continue;
        }
        if (line == "quit" || line == "exit") {
            std::cout << "[ SESSION CLOSED ]\n";
            std::cout.flush();
            return std::cout ? 0 : 3;
        }
        if (!write_conversion(std::cout, line, style)) {
            std::cerr << "error: failed to write binary output\n";
            return 3;
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        // Convert broken-pipe writes into stream errors so they receive a status code.
        if (std::signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
            std::cerr << "error: unable to configure broken-pipe handling\n";
            return 3;
        }

        Options options;
        std::string error;
        bool show_help = false;
        bool show_version = false;

        if (!parse_options(argc, argv, options, error, show_help, show_version)) {
            std::cerr << "error: " << error
                      << "\nTry 'string2binary --help' for usage.\n";
            return 2;
        }
        if (show_help) {
            print_help(std::cout);
            std::cout.flush();
            return std::cout ? 0 : 3;
        }
        if (show_version) {
            print_version(std::cout);
            std::cout.flush();
            return std::cout ? 0 : 3;
        }

        const TerminalStyle style = terminal_style(options.no_color);
        const bool interactive = !options.has_text &&
                                 ::isatty(STDIN_FILENO) == 1 && style.decorated;
        if (interactive) {
            return run_interactive(style);
        }

        if (!options.has_text) {
            const ReadResult result = read_bounded_line(std::cin, options.text);
            if (result == ReadResult::end_of_input) {
                std::cerr << "error: no input received; provide STRING or pipe one line to stdin\n";
                return 2;
            }
            if (result == ReadResult::too_long) {
                std::cerr << "error: input exceeds the " << kMaxInputBytes
                          << "-byte limit\n";
                return 2;
            }
            if (result == ReadResult::read_error) {
                std::cerr << "error: failed while reading standard input\n";
                return 3;
            }
        }

        if (style.decorated) {
            write_banner(std::cout, style.color);
        }
        if (!write_conversion(std::cout, options.text, style)) {
            std::cerr << "error: failed to write binary output\n";
            return 3;
        }
        return 0;
    } catch (const std::bad_alloc&) {
        std::cerr << "error: memory allocation failed\n";
        return 3;
    } catch (const std::exception& exception) {
        std::cerr << "error: unexpected failure: " << exception.what() << '\n';
        return 3;
    } catch (...) {
        std::cerr << "error: unexpected non-standard failure\n";
        return 3;
    }
}
