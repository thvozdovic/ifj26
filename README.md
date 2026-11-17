# IFJ26 to IFJcode26 C Compiler

## DevDependencies

- make
- gcc (compiler)
- clang-format
- [Criterion](https://github.com/snaipe/criterion) (testing)

## Build

```make
make            # builds into ./ifj26
make clean
make format     # runs clang-format on all sources
make test       # builds ./test_runner and runs all tests
make e2e        # runs end-to-end tests on all test cases in ./tests/e2e
```

## Usage

`./ifj26 < program.ifj26 > program.ifjcode`

To print tokens from the scanner, use the `--tokens` flag, example:

`./ifj26 < ./tests/e2e/lexical/at_space.1.ifj26 --tokens`

TODO: remove after implementing the rest of the pipeline. The compiler currently only performs scannning.

Reads ifj26 code from `stdin`, outputs exit code 0 and the compiled IFJcode26 to `stdout` if successful,
or returns the appropriate error code.

## Project structure

Source code is located in the `/src` subfolder.

- `scanner.c/h` lexical analysis
- `parser.c/h` syntax analysis
- `hashtable.c/h` hashtable implementation
- `symtable.c/h` symbol table
- `codegen.c/h` IFJcode26 generation

# Style guide

Make sure your .clang-format is being used and your code is formatted according to it (with `make format` or by formatting on save in your IDE).
Naming conventions:

- CamelCase with a capital first letter for type names (`TokenType`, `DynStr`)
- snake_case for functions (`scanner_init`)
- camelCase with a lowercase first letter for variables (`prevToken`)
- constants and enums are in uppercase with underscores (`TOK_KW_IF`)
