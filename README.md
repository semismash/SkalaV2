<h1 align="center">SuperSkala</h1>

<p align="center">
  <em>A reusable, ISA-agnostic assembler written in C++23 (previously SkalaV2).</em><br>
  <sub>First target: <b>MDA</b>, the protocol emulator ASIC of the Jane Street 2026 challenge.</sub>
</p>

> [!NOTE]
> These notes are made keeping the MDA version in mind, but much of the design carries over to versions of this assembler for other ISAs. Everything specific to one ISA (instruction table, vocabulary, pseudoinstruction definitions, directive table, memory model and output writers) sits behind one target description interface, with the MDA details inside it and not in the core. Nodes such as IMem, DMem and EntryN, and things like magic bytes, belong to the MDA target, and the core keeps generic symbol, instruction, pseudoinstruction, directive and macro nodes.
>
> The target description is plain data in five sections (keywords, instructions, pseudoinstructions, directives and the memory layout) plus a few program rules. The core has no idea what a "mnemonic" or a "register" is: everything the user can write is a keyword with a group and a value, matched against token patterns.

## Contents

- [Stages overview](#stages-overview)
- [Pipeline](#pipeline)
  - [Lexing](#lexing) · [Tokens](#tokens) · [Parsing (raw lines)](#parsing-raw-lines)
  - [AST](#ast) · [Symbol tables](#symbol-tables) · [Macros](#macros)
  - [Semantic analysis](#semantic-analysis) · [Expansion](#expansion)
  - [Layout & linking](#layout--linking) · [Encoding](#encoding)
- [Directives](#directives)
- [Failure policy](#failure-policy)
- [File structure](#file-structure)
- [Target description (`target.hpp`)](#target-description-targethpp)
- [Future work](#future-work)
- [Tentative questions](#tentative-questions)
- [Changes made during implementation](#changes-made-during-implementation)

## Stages overview

```mermaid
flowchart LR
    A[Source] --> B[1. Lexing]
    B -->|tokens| C[2. Parsing]
    C -->|raw lines| D[3. Classification]
    D -->|AST + symbol tables| E[4. Semantic analysis]
    E --> F[5. Expansion]
    F --> G[6. Layout & linking]
    G -->|flat IR| H[7. Encoding]
    H -->|image| I[Writers]
    F -.->|called every iteration| G
```

| # | Stage | What it does |
|---|-------|--------------|
| 1 | **Lexing** | Builds the token stream from characters. Flat token stream, no structure. |
| 2 | **Parsing** | Parses tokens line-by-line into raw lines (the labels at the start of the line plus the remaining tokens). Simply uses token indicators to build structure, has no knowledge of any semantic meaning. The result is a flat list of lines, not a tree. |
| 3 | **Classification** | Turns the raw lines into proper AST nodes by matching them against the target's token patterns, and resolving keywords based on token structure. Additionally, builds macro structures and caches them for next stage. Frontend directives work here. |
| 4 | **Semantic analysis** | Analyzes the semantic structure of the AST and all its nodes and elements. This includes instructions, operands, labels, pseudoinstructions, directives, macros etc. Only analysis the semantic structure and catches certain errors early. |
| 5 | **Expansion** | Macros & pseudoinstructions. First, macros are directly copy pasted from the cached structure to expand the nodes (once). Then, pseudoinstructions are expanded based on the set spec, inside the layout loop, so that their size can follow the distance to their target. |
| 6 | **Layout & linking** | Flattens the AST structure, builds the memory layout, and links based on size and memory addresses. Allocates memory using backend directives. Final stage where assembly can fail. |
| 7 | **Encoding** | Encodes the flattened representation into instructions accordingly, based on different layouts and memory maps. In addition, the loader byte stream, including any meta bytes the MDA chip needs to detect and program during loading, is produced by an optional writer of the MDA target and not by encoding. The output of every stage can be serialized to text or JSON, so that each stage can be dumped and tested on its own. |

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

- Tokens emitted by the lexer and used by the parser to build the raw lines.
- A token is the token variant plus its file location (file id, line, column).
- List of Lexer tokens are as follows -

| # | Token | Description |
|---|-------|-------------|
| 1 | **Identifier** | Identifiers, may or may not be a keyword, can contain alphanumeric characters or underscores, cannot start with numeric character |
| 2 | **Prefixed** | Prefixed identifier with punctuator, may or may not be a keyword |
| 3 | **NumLiteral** | Numerical literals (Decimals, `0b` Binary, `0o` Octal, `0x` Hexadecimal). The token keeps the unsigned 64-bit value as written, the classifier converts it to the signed 64-bit Num and range checks it. |
| 4 | **StrLiteral** | String literals (Use double quotes) |
| 5 | **Punctuator** | Punctuation, following supported sigils are - `':', ',', '.', '#', '=', '"', '\', '$', '(', ')', '@', '-', '|'` (Please note, mathematical expressions are not yet supported) |
| 6 | **Newline** | Newline (used |
| 7 | **EOF** | End of file token |
| 8 | **Unknown** | Something the lexer rejected. Holds a TokenError (`InvalidCharacter`, `UnterminatedString`, `BadNumberLiteral`) and, only for `InvalidCharacter`, the offending character. The error is reported with the token's location (see [(\*7)](#tentative-questions)). |

- Lexer automatically accounts for a lack of a newline at EOF by inserting a blank characters at the end of the input character stream.
- Lexer automatically detects comments and accounts for nested multiline comments. They are not converted into tokens.

### Parsing (raw lines)

- Reads the token stream line by line and produces a flat list of raw lines. A raw line holds: the location of the line, its labels (zero or more, each with its own location), and the remaining tokens of the line (without the newline).
- A label is an identifier followed by the label marker `:` at the start of a line. The marker is hardcoded in the parser, and the label and its colon are consumed there, so the classifier and the target's token patterns never see them.
- A line with only labels has no remaining tokens, blank lines produce nothing.
- The parser has no semantic knowledge, matching tokens against instructions, pseudoinstructions, directives and macros is the classifier's job.
- The raw lines are a separate type from the AST (a stage after the classifier can never see an unclassified line). Macro bodies do not use them, they are stored as classified AST nodes.

### AST

- Built by the classifier from the raw lines for the assembler to process.
- Not a traditional AST one would see in a programming language, instead contains a relatively basic and linear structure: one flat vector of nodes in source order, addressed by position (a 32-bit `NodeLoc`), with the root node always at position 0.
- Every node, whatever its kind, is a variant of the kind structs inside one small wrapper node that also holds its source location and its parent (the node it hangs off: the root for source lines, or the macro call that produced it for expanded code, empty only for the root). Walking up the parents gives the "in expansion of ..." chain for error messages.
- Only the root node and macro call nodes have children (a list of positions), everything else is a leaf.
- Following are the different types of AST nodes in the Refined AST structure (after classification) - [(\*1)](#tentative-questions)

| # | Node | Description |
|---|------|-------------|
| 1 | **Root** | Root Node of the AST, holds the top level order of the file, all nodes branch down from there. |
| 2 | **Symbol** | A label definition, holds the table id of its variable in the symbol table (labels at the start of a line each give one node). |
| 3 | **Inst** | Instruction, with its instruction id and the matched fields (field id + value pairs, see [Target description](#target-description-targethpp)) [(\*2)](#tentative-questions) |
| 4 | **PsInst** | Pseudoinstruction, same as above with its pseudoinstruction id. It is never changed after classification, the layout keeps the expansion it currently uses on the side. |
| 5 | **Dir** | Directive, holds the directive id and the filled in directive (a variant of one struct per action). Both backend and frontend directives get a node, and frontend ones stay so that a symbol defined by them (`.equ`) can point back at its node. A section switch (`.text`, `.data`, ...) is also a Dir Node, the layout tracks the current section while it walks the nodes. |
| 6 | **MacroDef** | A stub left where `.macro` ... `.endm` was, holds the table id of the macro. The body is not in the AST, it lives in the macro table. |
| 7 | **MacroCall** | A call of a macro, holds the table id of the macro and (once expanded) the positions of the copied body nodes as its children. |

- The AST is only ever added to through one function (`add`: type, location, parent), which also records the new node as a child of the parent and returns its position. A parent that cannot have children, or a position that does not exist, is a broken invariant of the assembler and panics, reads are checked with `assert` only.
- Three separate layers: the raw lines (`frontend/parser.hpp`), the classified AST (`core/ast.hpp`) and the flat IR after layout (`core/ir.hpp`, see [Layout & linking](#layout--linking)).
- Front end directives work here, in the classification stage, hence refining the AST structure.
- Builds Symbol Tables (the variable table and the macro table) separately.

### Symbol tables

- Two tables, both a plain vector of entries plus a name lookup. An entry's position in its vector is its id (`TableID`, `std::size_t`), no id is stored in the entry itself.
- **Variable table:** labels, `.equ`/`.set` constants and linker symbols share one namespace. An entry holds the name, the position of the defining node, the file location, the value (empty until known) and the memory block index it lives in (set by layout). A symbol is defined once, a second definition of the same name is an error that points back at the first one.
- **Macro table:** macros have their own namespace. An entry holds the name, the position of its stub node, the file location and the body (a vector of classified AST nodes).
- Registers, flags and other vocabulary are keywords of the target, they are not in these tables. Linker symbols are loaded when the assembler starts.
- Operations: `define` (returns the new id, or the existing id on a duplicate name), `find` (by name), `get` (by id, checked with `assert`) and `size`. The variable table also has the setters for value and memory index used by layout.
- A use of a symbol is not stored in the table. It is a symbol reference (name, optional bit slice) inside an operand of some node, and that node holds the location used for errors. Labels can be referenced before they are defined, so references are only resolved after the whole file is classified.

### Macros

- Macros take no parameters (kept simple, may be added later).
- A macro is called by its bare name at the start of a line (like the rest of GAS). A macro cannot share its name with a keyword or a pseudoinstruction of the target.
- `.macro NAME` starts recording: the classifier classifies the following lines into AST nodes and stores them in the macro table (not in the AST) until `.endm`. Only the stub node stays in the AST. Nested `.macro` is an error.
- A macro must be defined before it is used, it cannot be redefined, and a call inside a macro body is resolved when the body is classified (the call node holds the callee's id). A macro therefore cannot call itself, and a cycle (A calls B calls C calls A) is impossible by construction, so no recursion detection or depth limit is needed.
- Labels are not allowed in macro bodies (each expansion would define the same label again). Local labels are left for a later version.
- Expansion copies the body nodes to the end of the AST as children of the call node (nested calls are expanded the same way), so every position that already exists stays valid.

### Semantic analysis

- Checks every transformed AST node with respect to a table structure and see if the format and individual tokens match
- If there is any error, semantic analysis will still proceed to catch other errors, jumping to the next node/branch directly. However, the steps past semantic analysis will not proceed.
- Errors are reported and logged separately. Log file will be created for errors if specified as a flag during assembly.
- Checks generated symbol tables for semantic integrity [(\*3)](#tentative-questions). This includes that every symbol reference names a symbol that exists, and that operands of directives that decide the layout (`.skip`, `.align` and so on) are constants and not labels (the value of a label is only known after layout).
- The check for a single node is a standalone function that other stages can call, so macro arguments, nodes created by directives and the layout verification reuse the same operand rules.

### Expansion

- Using the symbol tables, expand macros and pseudoinstructions. This particular step cannot fail as it has already been validated by the sema.
- Macros are expanded first, once, based on definitions in the macro table (see [Macros](#macros)). Then pseudoinstructions are expanded based on the target's pseudoinstruction definitions.
- A pseudoinstruction has an ordered list of expansions (smallest first). Each expansion has conditions on the values of the matched fields (compared with constants or with each other, or whether a field is a symbol), all of which must hold. The expansions whose conditions hold are the kept ones, in order. Conditions never look at addresses.
- An expansion is a list of instructions to emit. Each emitted instruction names an instruction id and assigns its fields from: a field the user wrote (optionally a bit slice of it), a constant, or a local label (an address of a spot inside the same expansion).
- Relaxable pseudoinstructions (the ones whose size depends on the distance to their target, such as the conditional jump and call forms) are the ones where an emitted instruction sets a pc-relative field from a symbol. Which kept expansion is used for them cannot be decided here, addresses do not exist yet. So the expansion of pseudoinstructions is a function of the AST and the current choice per pseudoinstruction (an index into its kept expansions), which the layout loop calls on every iteration. The AST is never changed by it, its output is a flat list of instructions, each remembering the pseudoinstruction it came from.
- Pseudoinstructions that need an instruction no user can write (for example the suffix of `lli`) emit a hidden instruction: an instruction with an empty token pattern, which is never matched from source.
- Expansion can only be trusted not to fail if the assembler's own pseudoinstruction templates are valid, so a target self-check (a test or a startup check) verifies that every template produces valid instructions across its whole guard range.
- Expanded nodes keep the origin of the call that produced them (through the parent of the macro copies, and through the pseudoinstruction an emitted instruction came from).

### Layout & linking

- Builds the Memory Layout of the program based on AST structure and Linker file (specified in TOML, will be changed to linker script later on).
- Dual role of both analysis and layout:
  - Begins with reading `linker.toml` to load parameters [(\*5)](#tentative-questions).
  - Consumes and executes backend directives, hence modifying the AST structure one last time. [(\*6)](#tentative-questions)
  - Analyzes the layout of the program (including checking labels, see [(\*3)](#tentative-questions) for more clarification), and compares against linker. Layout verification checks against address and program size constraints, and flags accordingly. If fails, then assembly stops, and returns errors with logging.
  - If it passes, split and flatten the AST (kind of like an IR, but more like a Linked List) accordingly based on the memory spans.
- Layout is one stage from the outside, but it is organized into named sub-phases, each with its own dumpable output: consuming the backend directives, the size and address loop, verification, and flattening.
- The size and address loop works like this: every pseudoinstruction starts at its smallest kept expansion. Each iteration expands the pseudoinstructions with the current choices, gives every item an offset, places the sections, computes the label values, and checks every relaxable instruction (a pc-relative field assigned from a symbol) against the width, signedness and bias of its field. A pseudoinstruction whose instruction does not fit moves to its next larger expansion, and the loop repeats until nothing changes (forms only grow, so the loop terminates, and every pseudoinstruction ends at the smallest form that works, no instruction is wasted). The check is on the emitted instruction and not on the pseudoinstruction as a whole, because where the instruction sits inside the expansion changes its distance.
- The choices (one per pseudoinstruction) are kept by the layout, not in the AST. The AST stays unchanged after classification and all its positions stay valid.
- Each iteration costs O(n) in the number of instructions. Almost every program finishes in one to four iterations, the worst case is a chain where each iteration grows one pseudoinstruction, giving O(n²). Label values are looked up by id, not by name, inside the loop.
- All addresses inside the loop come from one small interface (build, address of a position, grow a position by some units, size), so the simple version (prefix sums recomputed every iteration) can later be replaced without touching the AST, the expander or the encoder (see [Future work](#future-work)).
- pc-relative offset = symbol address - (address of the instruction + `pc_base`). For a field with `imem_wrap` the offset is reduced modulo the size of the memory block the instruction lives in (the linker's size if it overrides the default) into the range -size/2 to size/2 - 1, so that a jump can reach all of the memory.
- `.align` is not legal in the text section, so alignment padding never depends on relaxable code in MDA (it would break the "forms only grow" argument if code and aligned data shared a memory block, keep this in mind for other ISAs).
- The flattened list (the IR, `core/ir.hpp`) is split per memory block. Each item has its address and is either a concrete instruction (instruction id and all fields as numbers) or data bytes. Every symbol is already a number, no names are left. The encoder and the writers only see this.
- Verification then sweeps everything that depends on an address: branch reach of plain instructions, operand expressions that contain addresses re-checked against their field ranges, an `lli` at the last instruction address, alignment, entry points and sections that fit their memory, and the form chosen by relaxable pseudoinstructions.
- Addresses are typed by unit (instruction memory addresses in halfwords, data memory addresses in bytes, and section offsets as their own type), and expression values are 64-bit signed integers, so mixing units is a compile error.
- Flattening keeps the source location and origin of every node.

### Encoding

- Fast infallible process, uses fast table matching to match the linear nodes to encoding formats.
- A failure during encoding is a bug in the assembler and not an error in the program, so it panics.
- Encoding produces a target-neutral image (segments of words, entry points, symbols and a source map).
- A word can be up to 256 bits wide, so the encoder needs a bit vector type for words and not a fixed integer. Bits that no encoding pattern covers are zero.
- Writers (JSON as the canonical one, listing, hex, raw) turn the image into files: a writer creates a new file, writes into it, and returns success upon completion with the completed output of the specified format.
- If specified in the ISA, specific magic bytes are added by the target's writer and not by encoding, either towards the beginning, end, or some other part of the program (perhaps hardcoded for now, but still easy and modular enough to change later).
- The loader byte stream (command codes, offsets and checksum) is an optional writer of the MDA target, kept separate so that verification is not compared against bytes the assembler built itself.

## Directives

- Two types -
  1. **Frontend directives:** Directives are resolved within the parser & classifier stages itself, and are used to build the AST accordingly
  2. **Backend directives:** Directives are used by the backend, such as in the layout stage, to build the program accordingly

| Kind | Directives |
|------|------------|
| Frontend | `.section`, `.text`, `.data`, `.bss`, `.rodata`, `.entryN`, `.equ/.set`, `.macro/.endm` |
| Backend | `.byte`, `.short/.hword`, `.int/.word`, `.ascii`, `.asciz/.string`, `.skip/.space`, `.align/.balign` |

- Directives are described by a directive table, with one entry per directive holding its id, token pattern (what the line must look like), the prototype of its action (the directive variant with the fixed parts set, the matched fields fill in the rest), whether it is frontend or backend, and the sections it is legal in (empty = anywhere). The handler is chosen by the action (the directive variant).
- Every directive takes a fixed number of operands, there are no list patterns (`.byte` takes one value). `.set` is the same as `.equ` (a redefinition is an error). Macros take no parameters.
- The default directives (the ones above that are not MDA specific) live in the core (`default_directives`) so that a new ISA does not have to add them again. Their ids, and the ids of their keywords and keyword groups, start at `0xF000`. A target keeps its own ids below that. The comma between the two operands of `.equ` is one constant in `default_directives` (empty = no separator) for ISAs whose syntax has no commas.
- The MDA specific directives (`.mda`, `.entryN`) are entries of the MDA target's own table, their action structs are in the core directive file for now.
- Program rules (in the target): an optional directive that must be first (`.mda`) and a list of directives that must appear exactly once (`.entryN`).
- Any new directives (such as `.include`, `.rept` or `.if`) are added as new entries in that table.

## Failure policy

- Mistakes in the user's program are errors, reported with a location, and broken invariants inside the assembler are panics.
- A broken invariant is something only the assembler's own code can cause (adding a child to a node that cannot have children, a position that does not exist). Those are panics (always on when the check is cheap, `assert` only in the inner loops), never an error value for the caller to handle.
- Lexing, parsing, classification and semantic analysis each report all of their errors, and then assembly stops before the next stage.
- Layout verification reports all of its violations, and then assembly stops.
- Expansion and encoding cannot fail on a valid program, so a failure in either is a bug and panics.

## File structure

- Only SuperSkala is covered here, the MDA specific parts live in `target/mda/`. The folders are the layers, and the files inside them are kept few on purpose (a file is split when it passes roughly 500 lines, not before).
- Dependency rule - `core` includes nothing else of ours. `frontend` and `backend` include only `core`, and never each other. `target/mda` includes only `core`. `assembler/` and `main.cpp` are the only places that know which target is used.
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
    ast.hpp/.cpp
    ir.hpp
    directive.hpp
    default_directives.hpp/.cpp
    target.hpp
    image.hpp
    error.hpp/.cpp
    symbol.hpp/.cpp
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

- **`main.cpp`** - Command line only. Reads the arguments, picks the target (calls `mda_target()`), builds the Options, calls the Assembler, and turns the result into the exit code (0 ok, 1 errors in the program, 2 usage or internal failure).

#### `src/assembler/`

- **`assembler.hpp/.cpp`** - The pipeline driver. Holds the Options struct (input path, output paths and writers, which stage outputs to dump, the log file flag, the linker file path), reads the linker config [(\*5)](#tentative-questions), runs the seven stages in order, and stops after a stage that reported errors. Owns the ErrorLog.

#### `src/core/` (shared by every stage, contains no knowledge of any ISA)

- **`types.hpp`** - Fixed-width aliases, FileLoc (file id, line, column), the 64-bit signed Num, the ids (FieldID, KeywordID, KwGroupID, InstructionID, PseudoInstID, DirectiveID, MemIndex, and TableID for the symbol tables), Slice (bits [lo, lo + width) of a value), SymbolReference (name + optional Slice), OperandValue (a number, a symbol reference or a string), MatchedFields (field id + OperandValue pairs), SecType (Text, Data, BSS, ROData), the typed address units (halfwords, bytes, section offsets), and the overload helper for variants.
- **`token.hpp`** - The token structs (Identifier, Prefixed, NumLiteral, StrLiteral, Punctuator, Newline, EOF, Unknown with its TokenError) and the Token (variant plus its location).
- **`ast.hpp/.cpp`** - The generic node kind structs (Root, Symbol, Inst, PsInst, Dir, MacroDef, MacroCall), the wrapper node (variant plus location plus parent), and the AST class (a flat vector of nodes with `add`, `get`, `children` and `size`).
- **`ir.hpp`** - The flattened list after layout: per memory block, items with an address and a concrete instruction (id + all fields as numbers) or data bytes. Every symbol is already a number.
- **`directive.hpp`** - The directive actions (one struct per action, and the Directive variant of them), the frontend/backend phase, and the reserved field ids that directive operands are matched into.
- **`default_directives.hpp/.cpp`** - The keywords and directive table entries every ISA gets (section directives, `.equ/.set`, `.macro/.endm`, the data directives, strings, space, align), with reserved ids from `0xF000`, and a function that adds them to a target.
- **`target.hpp`** - Everything the assembler needs to know about one ISA, header only. See [Target description](#target-description-targethpp) below for the model. Plus the Target struct that bundles the sections.
- **`image.hpp`** - The target-neutral output of encoding: segments of words, entry points, symbols and the source map.
- **`error.hpp/.cpp`** - Error, ErrorLog, the per-stage error enums, message formatting (file:line:col), the log file, and `panic()` for broken internal invariants.
- **`symbol.hpp/.cpp`** - The variable table and the macro table (see [Symbol tables](#symbol-tables)), both built on one small table template.
- **`operand_check.hpp/.cpp`** - The standalone per-node check against the target's descriptions. Called by the analyzer, and again by layout verification.
- **`dump.hpp/.cpp`** - Text and JSON serialization of every stage's output (tokens, raw lines, AST, layout, flattened list, image), so each stage can be dumped and tested on its own.

#### `src/frontend/`

- **`lexer.hpp/.cpp`** - Characters to tokens. Much of it is borrowed from the SkalaV1.1 lexer. Handles comments (including nested multiline ones) and the missing newline at EOF.
- **`parser.hpp/.cpp`** - Tokens to raw lines (labels plus the remaining tokens of each line), with no semantic knowledge. The raw line type lives here since only the parser and the classifier use it.
- **`classifier.hpp/.cpp`** - Matches the raw lines against the target's token patterns to build the AST nodes, runs the frontend directive handlers (`.section`, `.text` and the other section directives, `.entryN`, `.equ/.set`, `.macro/.endm`), records macro bodies, and fills the symbol tables. A bare name at the start of a line that is in the macro table becomes a macro call.
- **`analyzer.hpp/.cpp`** - Semantic analysis. Calls operand_check on every node and checks the symbol tables [(\*3)](#tentative-questions). Reports all errors it finds, then the pipeline stops.

#### `src/backend/`

- **`expander.hpp/.cpp`** - Macros first (once, by appending copies as children of the call), then the function that expands the pseudoinstructions for a given set of choices. Cannot fail on a valid program.
- **`layout.hpp/.cpp`** - Layout & Linking. The sub-phases (backend directives, size and address loop with relaxation, verification, flattening), the backend directive handlers (`.byte`, `.short/.hword`, `.int/.word`, `.ascii`, `.asciz`, `.skip`, `.align` and so on), the address interface, and layout's own data structures (placements, link map, the choices per pseudoinstruction).
- **`encoder.hpp/.cpp`** - Table matching of the flattened list to the encodings, produces the Image. A failure here is a bug and panics.
- **`writers.hpp/.cpp`** - The writer interface and the generic writers: JSON (canonical), listing, hex and raw.

#### `src/target/mda/` (the only folder that knows about MDA)

- **`mda_target.hpp/.cpp`** - `mda_target()` returns the MDA Target: the keywords (registers and the rest of the vocabulary), the pseudoinstruction definitions with their expansions, the directive table (including `.mda` and `.entryN`), and the memory model (IMEM in halfwords, DMEM in bytes). The optional loader byte stream writer goes here when it is added.
- **`mda_instructions.cpp`** - The instruction table (35 mnemonics, 37 encodings). Written by hand and checked against `isa.yaml` by a Python test (the assembler dumps its table as JSON), not generated from it.

#### `src/tests/` (Python only, not part of the C++ build)

- **`run_tests.py`** - The test runner.
- **`ref_encoder.py`** - Independent reference encoder, built from `isa.yaml`.
- **`cases/, programs/, golden/`** - Test inputs, assembly programs, and the golden dumps.

## Target description (`target.hpp`)

- Target file that points to the instruction, essentially serves as interface between assembler and ISA spec
- Assembler requires the following from target file (from ISA)
  - **Names:** Includes Mnemonics, Keywords, and other ISA specific terms
  - **Memory:** Bit unit sizes & widths, memory layouts, fields, padding, byte order (little-endian/big-endian)
  - **Prefixes:** Prefixes for sigiled elements and stuff (so pseudoinstructions, keywords, etc.)
  - **Instructions:** Includes mnemonic, format, and alternative representations
  - **Pseudoinstruction:** Includes mnemonic, format, alternative representation, and expanded instructions
  - **Directives:** Includes directive mnemonic, frontend/backend and respective mapped action (directives use ID tags and must be implemented directly in the assembler)
  - **Encoding:** Includes specific encoding formats, fieldwise, and corresponding to instruction, which sections go to which memory, etc.
  - **ISA-specific identifier:** For printing messages related to the assembler (ISA specific)
  - **Conditional expansions:** (FOR BOTH INSTRUCTIONS AND PSEUDOINSTRUCTIONS) Near and far form expansion based on range (other conditional expansions), constant operand based expansions (based on operand size), whether operand is label or number (or basically differing operands in general), optional operands (probably just use operand overloading), operand register comparison (e.g. for subtraction sequences in MDA).

### The model

The target is data, in five sections plus program rules (as it is in `target.hpp`):

| # | Section | Contents |
|---|---------|----------|
| 1 | **Keywords** | `KeywordSpec`: id, optional prefix (`@na` is prefix `@`, name `na`), name, a value, and the group it belongs to. The assembler knows no "register" or "mnemonic", a register is a keyword in a register group whose value is its number. |
| 2 | **Instructions** | `InstructionSpec`: id, token pattern (`tkn_pat`) and encoding pattern (`enc_pat`). An instruction always takes one slot. |
| 3 | **Pseudoinstructions** | `PseudoInstSpec`: id, token pattern, and the ordered expansions (`ps_exp`). |
| 4 | **Directives** | `DirectiveSpec` (see [Directives](#directives)). |
| 5 | **Memory layout** | `MemLayout`: the instruction width in bits, the memory blocks, and the bindings of sections to blocks. |
| + | **Program rules** | `ProgramRules` and the target's name for messages. |

#### Token patterns

A list of pieces that a line has to match in order:

| Piece | Matches | Stores |
|-------|---------|--------|
| Punct | a punctuator that must be there | nothing |
| Keyword | one exact keyword | nothing |
| Group | any keyword of a group | its value, in a field |
| Value | a number or a symbol | it, in a field |
| String | one string literal | it, in a field |

- Matching a line against a pattern fills the matched fields (field id + value pairs). The value is a number, a symbol reference (name and optional bit slice, its number is unknown until layout) or a string. Instructions, pseudoinstructions and directives share this: the same field ids, token patterns and matched fields.
- Two forms of one mnemonic (for example `add` with a destination register and `add` with an `@na` operand) are two instruction entries, with any bit that differs (like a writeback bit) as a constant in the encoding of each. When none match, the error shows the alternative that matched the most tokens.

#### Encoding patterns

A list of pieces, each is either:

- **a field:** field id, the bit ranges it goes into (the most significant range first, the ranges are `lo..hi`), signed or not, pc-relative or not, `pc_base` (default 1), `bias` (stored value = operand - bias) and `imem_wrap`
- **a fixed value:** a bit range and a constant (opcode, function codes, ...)

Bits that no piece covers are zero.

- **pc-relative:** the stored value is symbol address - (address of this instruction + `pc_base`). With `imem_wrap` the difference is reduced modulo the size of the memory block into -size/2 .. size/2 - 1.

#### Conditions and expansions

- **Conditions (of an expansion)** - compare a field with a constant, compare two fields, or check whether a field is a symbol (wanted true or false), with the comparison being one of `EQ`, `NE`, `GT`, `GE`, `LT`, `LE`. All conditions of an expansion must hold, an expansion without conditions always applies.
- **Expansions** - each has its conditions, the instructions it emits and the local labels placed at the end of it. An emitted instruction has an instruction id, the assignments of its fields (target field <- a field the user wrote with an optional slice, a constant, or a local label) and optionally the local label that it defines. Expansions are written smallest first.
- **The suffix of `lli`** - `lli` is a pseudoinstruction that expands to a hidden instruction with an empty token pattern (the head: the register and the high bits of the immediate) and a raw 16 bit instruction (the low 16 bits). Instructions with an empty pattern are never matched from source.

#### Memory blocks

Name, address bits, default size (can be overridden by the linker), whether it is instruction memory, padding (the contents are padded to a multiple of it, for data memory words) and byte order (per block). A section binding maps a section to the index of a block, the linker can override the sizes but not the bindings.

## Future work

### Fenwick tree (binary indexed tree) based relaxation

To be added later for very large programs. The simple loop is correct and fast enough for now, this is a speed up that sits behind the address interface of the layout.

**Idea:**

1. **Reserve the worst case:** for every pseudoinstruction, reserve as many slots as its largest kept expansion needs, so a pseudoinstruction growing never shifts the positions of what comes after it. Total slots `M = N + the sum of the largest sizes of the relaxable pseudoinstructions`.
2. **A Fenwick tree of size M** holds the size of every occupied slot (1 per slot, or the size in bytes for variable length instructions, which is what makes this usable for CISC). The address of a position is the prefix sum up to its slot, one query is O(log M), one update is O(log M). A table maps every original node to its first slot.
3. **`used_buf`:** for every pseudoinstruction, how many of its reserved slots are in use. When it grows from `s` to `s'` units, slots `s .. s'-1` of its reservation become occupied (one tree update each) and `used_buf` becomes `s'`.
4. **Per-instruction check:** for every relaxable (pseudoinstruction, emitted instruction, symbol) pair, the distance is taken from the tree, and the check is done on the emitted instruction's own field (where it sits inside the expansion matters), not on the pseudoinstruction as a whole.

**What is hard:** after a pseudoinstruction grows, only the branches whose span covers it can stop fitting. A BIT sweep over all pairs costs O(K log M), which is not better than the simple O(n) sweep. To really win, the affected branches must be found without scanning all of them, for example by keeping a slack per branch (how much it can still grow) in an interval structure (a segment tree with lazy updates) that can subtract a growth from all branches spanning a position and report the ones that went negative. That is the complicated part (roughly 150 to 250 lines of subtle code).

**Why it is still worth designing for:** it gives a worst case guarantee for massive programs, and the weighted tree generalizes to variable length instructions when CISC targets are added.

**How it fits in without changes elsewhere:** the AST stays unchanged, the choices stay in the layout, and all addresses already come from the one address interface (build, address of a position, grow, size), so only the implementation behind that interface changes.

**Priority stays the same as with the simple loop:** expansions are deterministic, and every pseudoinstruction ends at the smallest form that works, there is no wasted instruction.

### Other things for later versions

Local labels in macros, macro parameters, `.set` that allows redefinition, a use list per symbol (for unused symbol warnings), a hash lookup inside the symbol tables.

## Tentative questions

_(NOTE: These questions were specifically open ended questions for self-evaluation but also asked by AI to weigh specific design decisions)_

- **(\*1)** Inheritance or composition for designing the Node structure? Weigh between one parent AST node and either inherited child AST node structs or a field in the parent node struct which can contain the child ones. I personally always preferred composition due to my Rust experience and it generally being safer, but in this case perhaps inheritance was worth giving a shot. Also, doesn't just apply to this case, applies to other similar cases too.
- **(\*2)** Should we keep a set size to the number of operands here per instruction? Performance optimization by using a contiguous array like in SkalaV1.
- **(\*3)** Is this required? Or should we only do it in Layout & Linking directly? I'm specifically referring to labels here, cuz macros will def be checked by the sema for their definition.
- **(\*4)** Suggestion: For suffix instructions, should the assembler treat the node as pseudoinstructions and expand them directly itself? Think it might be easier as encoder will no longer have a special case for expanding suffix instruction and perhaps safer as we can check it before layout verification itself. _(Decision: yes, `lli` is a pseudoinstruction that expands to a hidden instruction, see [The model](#the-model))_
- **(\*5)** Should reading the `linker.toml` file specifically be done in layout? Or should we move it to assembler start?
- **(\*6)** Modify AST structure? Or instead create a new table that contains the locations of the directives, that will be inevitably flattened later on. _(Partly answered: the AST is not modified after classification, layout keeps its own data, and the flat IR is a separate type)_
- **(\*7)** Who reports lexer errors: the lexer when it makes an Unknown token, or the parser when it meets one? Leaning to the parser, so every lexer error is reported in one place and in order. Also open: where the label marker constant (`:`) lives, in the parser for now, or next to the default directives, to become a field of the target if an ISA needs another marker.
- **(\*8)** How do stages collect errors: one shared error list that every stage appends to, or does each stage return its own? Depends on `error.hpp`, to be decided when the parser function is written.

## Changes made during implementation

_(These changes were made during implementation time)_

1. **Nodes** -> Removed separate section nodes for now, entry nodes are only concerned by the memory layout segment, no separate IMem or DMem nodes.
2. **Debug** -> Changes dump.cpp/.hpp -> debug.cpp/.hpp
3. **Name** -> SkalaV2 renamed to SuperSkala (SkalaV1.1 keeps its name).
4. **Target** -> The data driven target (operand kinds and specs) was dropped for the simpler model in [Target description](#target-description-targethpp): five sections of data, token patterns, matched fields, encoding patterns and pseudoinstruction expansions shared with instructions.
5. **Nodes** -> New set: Root, Symbol, Inst, PsInst, Dir, MacroDef, MacroCall. A section switch is a directive. Wrapper node holds the parent instead of an origin, only root and macro calls have children, AST is one flat vector.
6. **Parsing** -> The parser now produces raw lines (labels plus remaining tokens) instead of a crude tree, the classifier builds the AST.
7. **Symbol tables** -> Two tables (variables, macros) instead of one interface with layers. Registers and flags are target keywords. Macro calls are bare names and not `$name`.
8. **Macros** -> No parameters, body stored as classified AST nodes in the macro table, defined before use, no redefinition, no labels inside, cycles impossible by construction.
9. **Expansion** -> Relaxable pseudoinstructions no longer stay in the AST as one node with candidate forms. Their expansion is a function of the current choices, called by the layout loop, and the choices are kept by the layout.
10. **Directives** -> Directive actions are variant structs (no wrapper), fixed operand counts, no list patterns, default directives with reserved ids in the core, program rules in the target.
11. **Tokens** -> Added the Unknown token (with TokenError), Token is a plain struct.