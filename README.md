# Skala V2

> **NOTE:** The below notes are made keeping the MDA version in mind, but much of the design carries over to versions of this assembler for other ISAs. Everything specific to one ISA (instruction table, vocabulary, pseudoinstruction definitions, directive table, memory model and output writers) sits behind one target description interface, with the MDA details inside it and not in the core. Nodes such as IMem, DMem and EntryN, and things like magic bytes, belong to the MDA target, and the core keeps generic section, instruction, directive, label and macro nodes.

## Stages overview

1. **Lexing** - Builds Token Stream from Characters. Flat token stream, no structure.
2. **Parsing** - Parses Tokens line-by-line to builds a crude AST like structure. Simply uses token indicators to build structure, has no knowledge of any semantic meaning. AST is not a traditionally programming language type AST, it's a basic tree structure that still linearly arranges statements at the lowest child nodes.
3. **Classification** - Refines AST node structure by resolving keywords based on token structure by transforming AST nodes into proper ones. Additionally, builds macro structures and caches them for next stage. Frontend directives work here.
4. **Semantic Analysis** - Analyzes the semantic structure of the AST and all its nodes and elements. This includes instructions, operands, labels, pseudoinstructions, directives, macros etc. Only analysis the semantic structure and catches certain errors early.
5. **Expansion** - Macros & Pseudoinstructions. First, macros are directly copy pasted from the cached structure to expand the nodes. Then, pseudoinstructions are expanded based on the set spec.
6. **Layout & Linking** - Flattens the AST structure, builds the memory layout, and links based on size and memory addresses. Allocates memory using backend directives. Final stage where assembly can fail.
7. **Encoding** - Encodes the flattened representation into instructions accordingly, based on different layouts and memory maps. In addition, the loader byte stream, including any meta bytes the MDA chip needs to detect and program during loading, is produced by an optional writer of the MDA target and not by encoding. The output of every stage can be serialized to text or JSON, so that each stage can be dumped and tested on its own.

## Pipeline

### Lexing

- Builds the token stream from characters, flat linear vector.
- Lexer is dumb, doesn't understand semantics. Can only throw certain trivial errors.
- Much of it can be borrowed from the existing lexer of SkalaV1.1
- Algorithm -
  - Lexer consumes token stream one by one.
  - Based on previous and next state transitions, build token.
  - Once token is built properly, wrap it w/ respective token struct and emit token.

### Tokens

- Tokens emitted by the lexer and used by the parser to build the syntax tree.
- List of Lexer tokens are as follows -
   1. **Identifier** - Identifiers, may or may not be a keyword, can contain alphanumeric characters or underscores, cannot start with numeric character
   2. **Prefixed** - Prefixed identifier with punctuator, may or may not be a keyword
   3. **NumLiteral** - Numerical literals (Decimals, '0b' Binary, '0o' Octal, '0x' Hexadecimal)
   4. **StrLiteral** - String literals (Use double quotes)
   5. **Punctuator** - Punctuation, following supported sigils are - `':', ',', '.', '#', '=', '"', '\', '$', '(', ')', '@', '-', '|'` (Please note, mathematical expressions are not yet supported)
   6. **Newline Token** - Newline (used
   7. **EOF** - End of file token
- Lexer automatically accounts for a lack of a newline at EOF by inserting a blank characters at the end of the input character stream.
- Lexer automatically detects comments and accounts for nested multiline comments. They are not converted into tokens.

### AST

- Abstract Syntax Tree, built by the parser for the assembler to process.
- Not a traditional AST one would see in a programming language, instead contains a relatively basic and linear structure.
- Created by Parser, refined by Classifier
- Every node, whatever its kind, is a variant of the kind structs inside one small wrapper node that also holds its source location and, for expanded code, its origin (the macro or pseudoinstruction call that produced it).
- Following are the different types of AST nodes in the Refined AST structure (after classification) - (\*1)
   1. **Root Node** - Root Node of the AST, all nodes branch down from there.
   2. **IMem Node** - For the instruction memory section
   3. **DMem Node** - For the data memory section
   4. **SecText Node** - For the `.text` section
   5. **SecData Node** - For the `.data` section
   6. **SecBSS Node** - For the `.bss` section
   7. **SecROD Node** - For the `.rodata` section
   8. **EntryN Node** - For the N entry (corresponding to the thread)
   9. **Inst Node** - Instruction, with continguous array of operands in the line (\*2)
   10. **PsInt Node** - Pseudoinstruction, same shit as above
   11. **Label Node** - Label, only one element
   12. **Dir Node** - Directive, specifically backend directives, frontend directives are consumed by the parser and classifier
   13. **Macro Node** - Macros, checked semantically once first rather than copy pasting and then checking (takes more time that way)
- Front end directives work here, in the classification stage, hence refining the AST structure.
- Builds Symbol Tables like Label Table, Macro Table etc. separately.
- All symbol tables are used through one symbol-table interface: labels and constants share one namespace, macros are a separate namespace used through $, registers, flags and other vocabulary are a read-only layer below, and linker symbols are loaded when the assembler starts.

### Semantic Analaysis

- Checks every transformed AST node with respect to a table structure and see if the format and individual tokens match
- If there is any error, semantic analysis will still proceed to catch other errors, jumping to the next node/branch directly. However, the steps past semantic analysis will not proceed.
- Errors are reported and logged separately. Log file will be created for errors if specified as a flag during assembly.
- Checks generated symbol tables for semantic integrity (\*3)
- The check for a single node is a standalone function that other stages can call, so macro arguments, nodes created by directives and the layout verification reuse the same operand rules.

### Expansion

- Using the symbol tables, expand macros and pseudoinstructions. This particular step cannot fail as it has already been validated by the sema.
- Macros are expanded first, based on definitions in the macro table. Then pseudoinstructions are expanded based on both the internal assembler table and the node pointers cached by the AST into a separate symbol table. (\*4)
- Relaxable pseudoinstructions (the ones whose size depends on the distance to their target, such as the conditional jump and call forms) are not expanded here, they stay as one node holding their candidate forms ordered by size, and the layout loop picks the form.
- Expansion can only be trusted not to fail if the assembler's own pseudoinstruction templates are valid, so a target self-check (a test or a startup check) verifies that every template produces valid instructions across its whole guard range.
- Expanded nodes keep the origin of the call that produced them.

### Layout & Linking

- Builds the Memory Layout of the program based on AST structure and Linker file (specified in TOML, will be changed to linker script later on).
- Dual role of both analysis and layout: 
  - Begins with reading `linker.toml` to load parameters (\*5).
  - Consumes and executes backend directives, hence modifying the AST structure one last time. (\*6)
  - Analyzes the layout of the program (including checking labels, see (\*3) for more clarification), and compares against linker. Layout verification checks against address and program size constraints, and flags accordingly. If fails, then assembly stops, and returns errors with logging.
  - If it passes, split and flatten the AST (kind of like an IR, but more like a Linked List) accordingly based on the memory spans.
- Layout is one stage from the outside, but it is organized into named sub-phases, each with its own dumpable output: consuming the backend directives, the size and address loop, verification, and flattening.
- The size and address loop gives every item an offset, places the sections, computes the label values, and moves a relaxable pseudoinstruction to its next larger form if its target is out of reach, repeating until nothing changes (forms only grow, so the loop terminates).
- Verification then sweeps everything that depends on an address: branch reach of plain instructions, operand expressions that contain addresses re-checked against their field ranges, an `lli` at the last instruction address, alignment, entry points and sections that fit their memory, and the form chosen by relaxable pseudoinstructions.
- Addresses are typed by unit (instruction memory addresses in halfwords, data memory addresses in bytes, and section offsets as their own type), and expression values are 64-bit signed integers, so mixing units is a compile error.
- Flattening keeps the source location and origin of every node.

### Encoding

- Fast infallible process, uses fast table matching to match the linear nodes to encoding formats.
- A failure during encoding is a bug in the assembler and not an error in the program, so it panics.
- Encoding produces a target-neutral image (segments of words, entry points, symbols and a source map).
- Writers (JSON as the canonical one, listing, hex, raw) turn the image into files: a writer creates a new file, writes into it, and returns success upon completion with the completed output of the specified format.
- If specified in the ISA, specific magic bytes are added by the target's writer and not by encoding, either towards the beginning, end, or some other part of the program (perhaps hardcoded for now, but still easy and modular enough to change later).
- The loader byte stream (command codes, offsets and checksum) is an optional writer of the MDA target, kept separate so that verification is not compared against bytes the assembler built itself.

## Directives

- Two types - 
   1. Frontend Directives: Directives are resolved within the parser & classifier stages itself, and are used to build the AST accordingly
   2. Backend Directives: Directives are used by the backend, such as in the layout stage, to build the program accordingly
- Given are the Frontend Directives - `.section`, `.text`, `.data`, `.bss`, `.rodata`, `.entryN`, `.equ/.set`, `.macro/.endm`
- Given are the Backend Directives - `.byte`, `.short/.hword`, `.int/.word`, `.ascii`, `.asciz/.string`, `.skip/.space`, `.align/.balign`
- Directives are described by a directive table, with one entry per directive holding its name, argument shape, whether it is frontend or backend, the sections it is legal in, and its handler.
- Any new directives (such as `.include`, `.rept` or `.if`) are added as new entries in that table.

## Failure policy

- Mistakes in the user's program are errors, reported with a location, and broken invariants inside the assembler are panics.
- Lexing, parsing, classification and semantic analysis each report all of their errors, and then assembly stops before the next stage.
- Layout verification reports all of its violations, and then assembly stops.
- Expansion and encoding cannot fail on a valid program, so a failure in either is a bug and panics.

## File structure

- Only SkalaV2 is covered here, the MDA specific parts live in target/mda/. The folders are the layers, and the files inside them are kept few on purpose (a file is split when it passes roughly 500 lines, not before).
- Dependency rule - core includes nothing else of ours. frontend and backend include only core, and never each other. target/mda includes only core. assembler/ and main.cpp are the only places that know which target is used.
- There is no target registry yet, as there is only one target. It is added when a second ISA appears.

### Layout of `src/`

```text
src/
  main.cpp
  assembler/
    assembler.hpp/.cpp
  core/
    types.hpp
    token.hpp
    ast.hpp
    target.hpp
    image.hpp
    error.hpp/.cpp
    symbol_table.hpp/.cpp
    operand_check.hpp/.cpp
    dump.hpp/.cpp
  frontend/
    lexer.hpp/.cpp
    parser.hpp/.cpp
    classifier.hpp/.cpp
    analyzer.hpp/.cpp
  backend/
    expander.hpp/.cpp
    layout.hpp/.cpp
    encoder.hpp/.cpp
    writers.hpp/.cpp
  target/
    mda/
      mda_target.hpp/.cpp
      mda_instructions.cpp
  tests/
    run_tests.py
    ref_encoder.py
    cases/  programs/  golden/
```

### What each file will hold

#### `src/`

- **`main.cpp`** - Command line only. Reads the arguments, picks the target (calls mda_target()), builds the Options, calls the Assembler, and turns the result into the exit code (0 ok, 1 errors in the program, 2 usage or internal failure).

#### `src/assembler/`

- **`assembler.hpp/.cpp`** - The pipeline driver. Holds the Options struct (input path, output paths and writers, which stage outputs to dump, the log file flag, the linker file path), reads the linker config (\*5), runs the seven stages in order, and stops after a stage that reported errors. Owns the ErrorLog.

#### `src/core/` (shared by every stage, contains no knowledge of any ISA)

- **`types.hpp`** - Fixed-width aliases, Location (file, line, column), Origin (the macro or pseudoinstruction call that produced a node), the 64-bit signed Value, the typed address units (halfwords, bytes, section offsets), and the overload helper for variants.
- **`token.hpp`** - The token structs (Identifier, Prefixed, NumLiteral, StrLiteral, Punctuator, Newline, EOF) and the Token variant with its location.
- **`ast.hpp`** - The generic node kind structs (Root, Section, Inst, PsInst, Label, Dir, Macro and so on), the wrapper node (variant plus location plus origin), and the macro definition type.
- **`target.hpp`** - Everything the assembler needs to know about one ISA, header only. The description types - instruction (mnemonic, operand kinds, encoding type, funct, fields with bit ranges and value ranges, reserved bits, suffix flag), pseudoinstruction (operand shape, template or candidate forms ordered by size, guard range), directive (a directive table entry), vocabulary (registers, flags, keywords) and memory model (memories, unit sizes, which section goes where). Plus the Target struct that bundles them with the target's extra writers.
- **`image.hpp`** - The target-neutral output of encoding: segments of words, entry points, symbols and the source map.
- **`error.hpp/.cpp`** - Error, ErrorLog, the per-stage error enums, message formatting (file:line:col), the log file, and panic() for broken internal invariants.
- **`symbol_table.hpp/.cpp`** - The one symbol-table interface: labels and constants share a namespace, macros have their own (used through $), vocabulary is a read-only layer below, and linker symbols are loaded when the assembler starts.
- **`operand_check.hpp/.cpp`** - The standalone per-node check against the target's descriptions. Called by the analyzer, and again by layout verification.
- **`dump.hpp/.cpp`** - Text and JSON serialization of every stage's output (tokens, AST, expanded AST, layout, flattened list, image), so each stage can be dumped and tested on its own.

#### `src/frontend/`

- **`lexer.hpp/.cpp`** - Characters to tokens. Much of it is borrowed from the SkalaV1.1 lexer. Handles comments (including nested multiline ones) and the missing newline at EOF.
- **`parser.hpp/.cpp`** - Tokens to the crude AST, line by line, with no semantic knowledge.
- **`classifier.hpp/.cpp`** - Refines the AST into the proper node kinds, runs the frontend directive handlers (`.section`, `.text` and the other section directives, `.entryN`, `.equ/.set`, `.macro/.endm`), builds the macro definitions and fills the symbol tables.
- **`analyzer.hpp/.cpp`** - Semantic analysis. Calls operand_check on every node and checks the symbol tables (\*3). Reports all errors it finds, then the pipeline stops.

#### `src/backend/`

- **`expander.hpp/.cpp`** - Macros first, then pseudoinstructions. Relaxable pseudoinstructions stay as one node holding their candidate forms. Cannot fail on a valid program.
- **`layout.hpp/.cpp`** - Layout & Linking. The sub-phases (backend directives, size and address loop with relaxation, verification, flattening), the backend directive handlers (`.byte`, `.short/.hword`, `.int/.word`, `.ascii`, `.asciz`, `.skip`, `.align` and so on), and layout's own data structures (placements, link map, the flattened list).
- **`encoder.hpp/.cpp`** - Table matching of the flattened list to the encodings, produces the Image. A failure here is a bug and panics.
- **`writers.hpp/.cpp`** - The writer interface and the generic writers: JSON (canonical), listing, hex and raw.

#### `src/target/mda/` (the only folder that knows about MDA)

- **`mda_target.hpp/.cpp`** - mda_target() returns the MDA Target: the vocabulary, the pseudoinstruction definitions with their relaxable forms, the directive table (including `.mda` and `.entryN`), and the memory model (IMEM in halfwords, DMEM in bytes). The optional loader byte stream writer goes here when it is added.
- **`mda_instructions.cpp`** - The instruction table (35 mnemonics, 37 encodings). Written by hand and checked against `isa.yaml` by a Python test (the assembler dumps its table as JSON), not generated from it.

#### `src/tests/` (Python only, not part of the C++ build)

- **`run_tests.py`** - The test runner.
- **`ref_encoder.py`** - Independent reference encoder, built from `isa.yaml`.
- **`cases/, programs/, golden/`** - Test inputs, assembly programs, and the golden dumps.

## Tentative questions

_(NOTE: These questions were specifically open ended questions for self-evaluation but also asked by AI to weigh specific design decisions)_

- **\(\*1)** Inheritance or composition for designing the Node structure? Weigh between one parent AST node and either inherited child AST node structs or a field in the parent node struct which can contain the child ones. I personally always preferred composition due to my Rust experience and it generally being safer, but in this case perhaps inheritance was worth giving a shot. Also, doesn't just apply to this case, applies to other similar cases too.
- **\(\*2)** Should we keep a set size to the number of operands here per instruction? Performance optimization by using a contiguous array like in SkalaV1.
- **\(\*3)** Is this required? Or should we only do it in Layout & Linking directly? I'm specifically referring to labels here, cuz macros will def be checked by the sema for their definition.
- **\(\*4)** Suggestion: For suffix instructions, should the assembler treat the node as pseudoinstructions and expand them directly itself? Think it might be easier as encoder will no longer have a special case for expanding suffix instruction and perhaps safer as we can check it before layout verification itself.
- **\(\*5)** Should reading the `linker.toml` file specifically be done in layout? Or should we move it to assembler start?
- **\(\*6)** Modify AST structure? Or instead create a new table that contains the locations of the directives, that will be inevitably flattened later on.
