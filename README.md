# IFJ26 to IFJcode26 C Compiler

## DevDependencies
- make
- gcc (compiler)
- clang-format
- Valgrind

## Build
```make
make            # builds into ./ifj26
make clean
make format     # runs clang-format on all sources
```

## Usage
```./ifj26 < program.ifj26 > program.ifjcode```

Reads ifj26 code from `stdin`, outputs exit code 0 and the compiled IFJcode26 to `stdout` if successful,
or returns the appropriate error code.

## Project structure
Source code is located in the `/src` subfolder.

- `scanner.c/h`     lexical analysis
- `parser.c/h`      syntax analysis
- `hashtable.c/h`   hashtable implementation
- `symtable.c/h`    symbol table
- `codegen.c/h`     IFJcode26 generation
