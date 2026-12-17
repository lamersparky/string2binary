# string2binary

A small C++17 terminal utility that converts a string into the binary representation of its input bytes. The terminal presentation uses a green/cyan Matrix-inspired interface when standard output is a terminal.

## Build

Requirements: a C++17 compiler (GCC 9+ or Clang 10+ recommended) and Make. No third-party libraries are required.

```sh
make
```

The executable is created at `build/string2binary`.

To install the packaged project at the requested workstation path, run `./install.sh`. It targets `/home/delta/gut/string2binary` and **refuses to proceed if that destination already exists**; it does not overwrite an existing project. The installer builds in a temporary staging directory and publishes the finished directory only after a successful build. Set `STRING2BINARY_DEST=/some/new/path` to test or select another destination; it still refuses to overwrite an existing path.

An alternative CMake build is supported:

```sh
cmake -S . -B cmake-build
cmake --build cmake-build
```

## Run

```sh
./build/string2binary "Hello, Lamer"
./build/string2binary --text "A string beginning with -"
printf 'Hello from stdin\n' | ./build/string2binary --no-color
```

Run with no arguments in a terminal to enter interactive mode. Enter a line to convert it. Enter `quit` or `exit` to close the session; Ctrl+D also closes it. When standard input is redirected, the program reads one line and converts it.

Options:

- `--text STRING`: supply the string explicitly (use this when it begins with a dash).
- `--no-color`: disable ANSI colors. The `NO_COLOR` environment variable also disables colors.
- `--help`: print usage and behavior.
- `--version`: print the program name and version.
- `--`: stop parsing options; the next argument is the positional string.

## Conversion rules and bounds

The program converts **bytes**, not Unicode code points. ASCII characters produce one 8-bit group each. Non-ASCII input is converted using its supplied encoding; UTF-8 characters therefore produce multiple 8-bit groups. Bytes are separated by one space. Empty input produces an empty output line (or an `(empty string)` marker in the decorated terminal view).

Input is limited to 65,536 bytes. Interactive input that exceeds the limit is drained and rejected so the user can retry. The program does not write or modify user files, create temporary files, or launch child processes. The input limit keeps the conversion workload bounded; process isolation would add complexity without a practical benefit for this operation.

## Tests

```sh
make test
```

The CLI test suite covers help/version, ASCII and UTF-8 conversion, empty strings, stdin, leading-dash input, invalid arguments/options, empty stdin, the input-size boundary, broken-pipe handling, color behavior, and (when the `script` utility is installed) interactive quit and EOF behavior. It currently contains 23 passing checks in the validated environment. The test script creates a temporary directory and removes it on exit.

## Engineering notes

- Exit status `0`: success; `2`: invalid or missing input/options; `3`: input/output stream failure.
- User-file reversibility is not applicable: this utility writes conversion results to standard output only.
- Temporary-file cleanup applies only to the test harness's `mktemp` directory; it is removed by a shell trap on normal exit and handled test failures. Forced termination or power loss may leave that test directory behind; the application itself creates no temporary files.
- The interactive prompt is intentionally terminal-only. In a redirected pipeline, output contains only the binary representation, making it practical to compose with other command-line tools.
- The implementation targets POSIX terminals (including Ubuntu/Linux) for terminal detection and uses only standard C++ plus the POSIX `isatty` interface.
