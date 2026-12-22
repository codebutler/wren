## Unreleased

### Language
- Optional type annotations, parsed and erased. `as` gives a declared name a
  type: parameters (`add(item as Item)`), returns (`find(name) as Contact or
  Null`, `count as Num { … }`), `var total as Num = 0`, loop variables
  (`for (c as Contact in list)`), block parameters (`{|c as Contact| … }`) and
  field declarations in a class body (`_items as List(of Item)`). A type is a
  name, `A or B`, type arguments `Map(of String, Contact)`, a function type
  `Fn(Item) as Bool`, a string literal `"left"`, a number literal `1` (a
  heading's `1 or 2 or 3`), or a parenthesized type.
  Classes, records and methods may declare type parameters, with optional
  bounds: `class Cache(of K, V as Widget) is Store(of K)`,
  `map(of U)(fn as Fn(T) as U)`. `record Contact { name as String }` describes
  a Map with known keys. None of it reaches the compiled function: the
  bytecode, constants and debug information of an annotated program are those
  of the program with its annotations deleted, and `test/api/annotations`
  holds it to that. `of`, `or`, `record` and `Fn` stay ordinary names outside
  a type; `(of)`, `(of, x)` and `(of as Num)` are still parameters named `of`.

### VM
- Symbol tables (method names, module variables, a class's fields) find a
  name through a hash index instead of a scan. The compiler looks up a method
  name at every declaration and call site, and the method-name table holds
  every signature any loaded module uses, so compiling a large library was
  quadratic in its size.

### API
- Add `WrenConfiguration.checkAnnotations` (off by default): the compiler
  tests each annotated method parameter on entry and an annotated method's
  result at each return, and a value that does not fit aborts the fiber with
  `TypeError: expected Contact for 'c', got Num`. Only classes the compiler
  can see where the method is compiled are tested (`List(of T)` as `List`,
  `Fn(…)` as `Fn`, `A or B`); an annotation with a literal, `Any`, or a name
  that is not a class in scope is not, and nor are block parameters. Off, an
  annotated program still compiles to exactly the unannotated one.
- A checked annotation asks its class: `A.admits(value)`, a new `Class`
  method that is `value is A` unless the class defines `static admits(_)`.
  A class that stands for a map with known keys can admit a map. A value's
  own `is(_)` no longer decides.
- Add a debugger line hook, `wrenSetLineHook`. It is called before the first
  instruction of each new line. The interpreter loop is now compiled twice
  (`wren_interpreter.inc`): without a hook the plain loop runs exactly as
  before, and installing or removing a hook moves execution between the two.
- Record local variable names, their scopes, and captured variable names for
  each function at compile time.
- Add stack inspection for debuggers: `wrenGetStackFrameCount`,
  `wrenGetStackFrame`, `wrenGetFrameVariableCount`, `wrenGetFrameVariable`,
  `wrenGetModuleVariableCount`, `wrenGetModuleVariableAt` and
  `wrenGetSlotClassName`.
- Add live method replacement for edit-and-continue, `wrenReplaceMethods`. It
  replaces a class's method bodies with those of another class compiled in the
  same module: instances keep their fields, subclasses that inherited a
  replaced method get the new one, static fields keep their values, and a
  running call finishes its old body. It refuses, changing nothing, when the
  superclass or the fields differ or a method would be removed.
- Record each class's own field names at class definition, so fields can be
  matched by name (`FIELD_NAMES` instruction, emitted only for classes with
  fields).
- Add an error hook, `wrenSetErrorHook`: called for a runtime error no
  `Fiber.try` will catch, before anything unwinds, so a debugger can stop on
  the failing line with the stack intact.
- Add set next statement, `wrenSetFrameLine`: move the stopped innermost frame
  to the first statement on a line of the same function. The compiler now
  records statement start offsets, and records its hidden locals (flagged, not
  shown) so a move can check which locals are in scope. From the error hook it
  discards the error and resumes there.
- Add `wrenEvaluateInFrame` (compile and run an expression or statements in a
  stopped frame's scope: locals, captured variables, `this`, the defining
  class's fields; assignments change the frame) and `wrenInterpretInHook`
  (run top-level code while a fiber is stopped in a hook).
- `wrenSetFrameLine` can move a frame onto its method's replaced body: after
  `wrenReplaceMethods`, a stopped call can continue from a line of the new
  body when its locals there match the frame's by name and slot.
- Add `wrenGetInstanceFieldCount`, `wrenGetInstanceField` (with the field's
  name) and `wrenGetMapEntry` for inspecting values.

### Fixes
- `wrenEnsureSlots` clears the slots it adds; they could hold stale values the
  collector then traced.
- The compiler lexes its first two tokens after it is rooted; under
  `WREN_DEBUG_GC_STRESS` the first name token's string was freed before use.

## 0.4.0

### Language
- Add `continue` keyword
- Add `as`: `import "..." for Name as OtherName`
- Add Support positive sign in scientific notation
- Add Fiber.try(value) to complement Fiber.call(value)
- Allow `.` to be on a different line (for fluent/builder APIs)

### Modules
- Random: Random.sample optimizations
- List:
  - add `list.sort()` and `list.sort {|a, b| ... }` (quicksort)
  - add `list.swap(index0, index1)` for swapping elements within a list
  - add `list.indexOf(value)` for finding values in a list
- Num:
  - add `Num.tau`
  - add `Num.nan`
  - add `Num.infinity`
  - add `min(other)`
  - add `max(other)`
  - add `clamp(min, max)`
  - add `exp`
  - add `log2`

### Fixes
- Fix stack corruption related to `Fn` calls
- Fix a byte offset bug in CODE_IMPORT_VARIABLE
- Fix some stack corruptions related to multiple wrenInterpret calls
- Fixed crash when GC collects module during import
- Fix `Bool`, `Num` and `Null` allowing subclassing, which is invalid

### API
- BREAKING: Add `userData` to `wrenReallocateFn`
- BREAKING: Add `WrenLoadModuleResult` which has a `onComplete` callback, allowing freeing module strings
- Add `wrenHasVariable` and `wrenHasModule` queries, for use with `wrenGetVariable`
- Add `wrenSetListElement` to complement `wrenGetListElement`, and allow negative index for both
- Add Map functions to API
  - wrenSetSlotNewMap
  - wrenGetMapCount
  - wrenGetMapContainsKey
  - wrenGetMapValue
  - wrenSetMapValue
  - wrenRemoveMapValue

### Other
- build; add util/generate_docs.py for regenerating project files
- vm; Allow computed goto when using clang on Windows
- vm; WREN_MAX_TEMP_ROOTS default is 8 (instead of 5)
- vm; GC debug times are printed in milliseconds, not seconds

## 0.3.0

0.3.0 is a fairly specific release, aimed at fixing build issues across platforms,
streamlining the process for new users and making embedding easier.
This is a stepping stone for working on language features and improving the VM,
hacking on the docs and the VM is simpler than ever!

Builds now work out of the box on all primary platforms.
Previously there was issues on Windows and other platforms due to unix-ey workflows being the default.

All the python scripts have also been fixed and updated (to python 3), and work consistently
across all platforms out of the box too (including the tests, benchmarks, metrics etc).
Like before, there was some things that didn't hold up on Windows or Mac. Fixed!

A lot of work has been done to also clarify the distinction between the CLI project and the VM,
as well as [move the CLI to its own repo](https://github.com/wren-lang/wren-cli/)!
This removes a lot of code that wasn't being used, and also been clarified the project structure.

Docs have also had a clean up, and a new page to try Wren directly on the doc page was added.

### Language/VM

- CLI moved to own repo
- Use premake for project generation, see projects/
- Fix builds across platforms. "Just works" on all primary platforms.
- Fix amalgamated script generator and amalgamated build
- Fix unicode parsing and other issues in all python scripts
- All python scripts are python3 now, and run on all platforms correctly
- Test runner isolated and unified for VM tests
- Remove SASS and Pygments requirements from docs, just python now
- Updated docs to clarify VM/CLI split
- Added Try page for running wren code in the docs

## 0.2.0

0.2.0 spans a pretty wide time period with [around 290 commits](https://github.com/wren-lang/wren/compare/0.1.0...main).
This includes many bug fixes, improvements, clarity in the
code and documentation and so on. There's too many to explicitly list.
Below is the obvious user facing stuff that was easy to spot in the history.

Most noteworthy is that 'relative imports' are a slightly breaking change,
but help pave the way forward toward a consistency for modules.

### Language/VM

- `import` was made smarter, differentiating relative from logical
- `Fiber` can now accept a value from the first `call`/`transfer`
- Added `String.trim`, `String.trimEnd`, `String.trimStart` variants
- Added `String.split`, `String.replace`, `String.fromByte`
- Added `String.indexOf(needle, startIndex)`
- Added `Sequence.take` and `Sequence.skip`
- Added `List.filled(count, value)`
- Added `Num.pow`, `Num.log`, `Num.round`
- Added `Num.largest`, `Num.smallest`
- Added `Map` iteration (`MapEntry`)

#### C API

- Added `wren.hpp` for use in c++
- Added void* user data to `WrenVM`
- Allow hosts with no module loader to still load optional modules.
- Added `wrenAbortFiber`

### CLI
Please note that beyond 0.2.0 the CLI will have it's own changelog.
This list is not exhaustive. For a fuller history see the commit log above.

- Add path module
- Add `--version`
- Add REPL written in Wren
- Add Stdin.isTerminal
- Added Platform class
- Rename `process` module to `os`

## 0.1.0

First declared version. Everything is new!
