#ifndef wren_h
#define wren_h

#include <stdarg.h>
#include <stdlib.h>
#include <stdbool.h>

// The Wren semantic version number components.
#define WREN_VERSION_MAJOR 0
#define WREN_VERSION_MINOR 4
#define WREN_VERSION_PATCH 0

// A human-friendly string representation of the version.
#define WREN_VERSION_STRING "0.4.0"

// A monotonically increasing numeric representation of the version number. Use
// this if you want to do range checks over versions.
#define WREN_VERSION_NUMBER (WREN_VERSION_MAJOR * 1000000 +                    \
                             WREN_VERSION_MINOR * 1000 +                       \
                             WREN_VERSION_PATCH)

#ifndef WREN_API
  #if defined(_MSC_VER) && defined(WREN_API_DLLEXPORT)
    #define WREN_API __declspec( dllexport )
  #else
    #define WREN_API
  #endif
#endif //WREN_API

// A single virtual machine for executing Wren code.
//
// Wren has no global state, so all state stored by a running interpreter lives
// here.
typedef struct WrenVM WrenVM;

// A handle to a Wren object.
//
// This lets code outside of the VM hold a persistent reference to an object.
// After a handle is acquired, and until it is released, this ensures the
// garbage collector will not reclaim the object it references.
typedef struct WrenHandle WrenHandle;

// A generic allocation function that handles all explicit memory management
// used by Wren. It's used like so:
//
// - To allocate new memory, [memory] is NULL and [newSize] is the desired
//   size. It should return the allocated memory or NULL on failure.
//
// - To attempt to grow an existing allocation, [memory] is the memory, and
//   [newSize] is the desired size. It should return [memory] if it was able to
//   grow it in place, or a new pointer if it had to move it.
//
// - To shrink memory, [memory] and [newSize] are the same as above but it will
//   always return [memory].
//
// - To free memory, [memory] will be the memory to free and [newSize] will be
//   zero. It should return NULL.
typedef void* (*WrenReallocateFn)(void* memory, size_t newSize, void* userData);

// A function callable from Wren code, but implemented in C.
typedef void (*WrenForeignMethodFn)(WrenVM* vm);

// A finalizer function for freeing resources owned by an instance of a foreign
// class. Unlike most foreign methods, finalizers do not have access to the VM
// and should not interact with it since it's in the middle of a garbage
// collection.
typedef void (*WrenFinalizerFn)(void* data);

// Gives the host a chance to canonicalize the imported module name,
// potentially taking into account the (previously resolved) name of the module
// that contains the import. Typically, this is used to implement relative
// imports.
typedef const char* (*WrenResolveModuleFn)(WrenVM* vm,
    const char* importer, const char* name);

// Forward declare
struct WrenLoadModuleResult;

// Called after loadModuleFn is called for module [name]. The original returned result
// is handed back to you in this callback, so that you can free memory if appropriate.
typedef void (*WrenLoadModuleCompleteFn)(WrenVM* vm, const char* name, struct WrenLoadModuleResult result);

// The result of a loadModuleFn call. 
// [source] is the source code for the module, or NULL if the module is not found.
// [onComplete] an optional callback that will be called once Wren is done with the result.
typedef struct WrenLoadModuleResult
{
  const char* source;
  WrenLoadModuleCompleteFn onComplete;
  void* userData;
} WrenLoadModuleResult;

// Loads and returns the source code for the module [name].
typedef WrenLoadModuleResult (*WrenLoadModuleFn)(WrenVM* vm, const char* name);

// Returns a pointer to a foreign method on [className] in [module] with
// [signature].
typedef WrenForeignMethodFn (*WrenBindForeignMethodFn)(WrenVM* vm,
    const char* module, const char* className, bool isStatic,
    const char* signature);

// Displays a string of text to the user.
typedef void (*WrenWriteFn)(WrenVM* vm, const char* text);

typedef enum
{
  // A syntax or resolution error detected at compile time.
  WREN_ERROR_COMPILE,

  // The error message for a runtime error.
  WREN_ERROR_RUNTIME,

  // One entry of a runtime error's stack trace.
  WREN_ERROR_STACK_TRACE
} WrenErrorType;

// Reports an error to the user.
//
// An error detected during compile time is reported by calling this once with
// [type] `WREN_ERROR_COMPILE`, the resolved name of the [module] and [line]
// where the error occurs, and the compiler's error [message].
//
// A runtime error is reported by calling this once with [type]
// `WREN_ERROR_RUNTIME`, no [module] or [line], and the runtime error's
// [message]. After that, a series of [type] `WREN_ERROR_STACK_TRACE` calls are
// made for each line in the stack trace. Each of those has the resolved
// [module] and [line] where the method or function is defined and [message] is
// the name of the method or function.
typedef void (*WrenErrorFn)(
    WrenVM* vm, WrenErrorType type, const char* module, int line,
    const char* message);

typedef struct
{
  // The callback invoked when the foreign object is created.
  //
  // This must be provided. Inside the body of this, it must call
  // [wrenSetSlotNewForeign()] exactly once.
  WrenForeignMethodFn allocate;

  // The callback invoked when the garbage collector is about to collect a
  // foreign object's memory.
  //
  // This may be `NULL` if the foreign class does not need to finalize.
  WrenFinalizerFn finalize;
} WrenForeignClassMethods;

// Returns a pair of pointers to the foreign methods used to allocate and
// finalize the data for instances of [className] in resolved [module].
typedef WrenForeignClassMethods (*WrenBindForeignClassFn)(
    WrenVM* vm, const char* module, const char* className);

typedef struct
{
  // The callback Wren will use to allocate, reallocate, and deallocate memory.
  //
  // If `NULL`, defaults to a built-in function that uses `realloc` and `free`.
  WrenReallocateFn reallocateFn;

  // The callback Wren uses to resolve a module name.
  //
  // Some host applications may wish to support "relative" imports, where the
  // meaning of an import string depends on the module that contains it. To
  // support that without baking any policy into Wren itself, the VM gives the
  // host a chance to resolve an import string.
  //
  // Before an import is loaded, it calls this, passing in the name of the
  // module that contains the import and the import string. The host app can
  // look at both of those and produce a new "canonical" string that uniquely
  // identifies the module. This string is then used as the name of the module
  // going forward. It is what is passed to [loadModuleFn], how duplicate
  // imports of the same module are detected, and how the module is reported in
  // stack traces.
  //
  // If you leave this function NULL, then the original import string is
  // treated as the resolved string.
  //
  // If an import cannot be resolved by the embedder, it should return NULL and
  // Wren will report that as a runtime error.
  //
  // Wren will take ownership of the string you return and free it for you, so
  // it should be allocated using the same allocation function you provide
  // above.
  WrenResolveModuleFn resolveModuleFn;

  // The callback Wren uses to load a module.
  //
  // Since Wren does not talk directly to the file system, it relies on the
  // embedder to physically locate and read the source code for a module. The
  // first time an import appears, Wren will call this and pass in the name of
  // the module being imported. The method will return a result, which contains
  // the source code for that module. Memory for the source is owned by the 
  // host application, and can be freed using the onComplete callback.
  //
  // This will only be called once for any given module name. Wren caches the
  // result internally so subsequent imports of the same module will use the
  // previous source and not call this.
  //
  // If a module with the given name could not be found by the embedder, it
  // should return NULL and Wren will report that as a runtime error.
  WrenLoadModuleFn loadModuleFn;

  // The callback Wren uses to find a foreign method and bind it to a class.
  //
  // When a foreign method is declared in a class, this will be called with the
  // foreign method's module, class, and signature when the class body is
  // executed. It should return a pointer to the foreign function that will be
  // bound to that method.
  //
  // If the foreign function could not be found, this should return NULL and
  // Wren will report it as runtime error.
  WrenBindForeignMethodFn bindForeignMethodFn;

  // The callback Wren uses to find a foreign class and get its foreign methods.
  //
  // When a foreign class is declared, this will be called with the class's
  // module and name when the class body is executed. It should return the
  // foreign functions uses to allocate and (optionally) finalize the bytes
  // stored in the foreign object when an instance is created.
  WrenBindForeignClassFn bindForeignClassFn;

  // The callback Wren uses to display text when `System.print()` or the other
  // related functions are called.
  //
  // If this is `NULL`, Wren discards any printed text.
  WrenWriteFn writeFn;

  // The callback Wren uses to report errors.
  //
  // When an error occurs, this will be called with the module name, line
  // number, and an error message. If this is `NULL`, Wren doesn't report any
  // errors.
  WrenErrorFn errorFn;

  // The number of bytes Wren will allocate before triggering the first garbage
  // collection.
  //
  // If zero, defaults to 10MB.
  size_t initialHeapSize;

  // After a collection occurs, the threshold for the next collection is
  // determined based on the number of bytes remaining in use. This allows Wren
  // to shrink its memory usage automatically after reclaiming a large amount
  // of memory.
  //
  // This can be used to ensure that the heap does not get too small, which can
  // in turn lead to a large number of collections afterwards as the heap grows
  // back to a usable size.
  //
  // If zero, defaults to 1MB.
  size_t minHeapSize;

  // Wren will resize the heap automatically as the number of bytes
  // remaining in use after a collection changes. This number determines the
  // amount of additional memory Wren will use after a collection, as a
  // percentage of the current heap size.
  //
  // For example, say that this is 50. After a garbage collection, when there
  // are 400 bytes of memory still in use, the next collection will be triggered
  // after a total of 600 bytes are allocated (including the 400 already in
  // use.)
  //
  // Setting this to a smaller number wastes less memory, but triggers more
  // frequent garbage collections.
  //
  // If zero, defaults to 50.
  int heapGrowthPercent;

  // User-defined data associated with the VM.
  void* userData;

  // Check type annotations at run time. When true, the compiler emits, at the
  // start of each method, a test of each annotated parameter, and a test of
  // the result at each return of a method whose signature is annotated. A
  // value that does not fit aborts the fiber with
  // "TypeError: expected Contact for 'c', got Num". Only a type the compiler
  // can see as a class is checked: a class name (an argument list is
  // checked shallowly: `List(of Item)` is `is List`), a function type (`is
  // Fn`), and `or` of those. An annotation with anything else in it (a
  // literal, `Any`, a name that is not a class in scope where the method is
  // compiled) is not checked. Block parameters are not checked. A test asks
  // the class, `A.admits(value)`: `value is A` unless the class defines
  // `static admits(_)` to admit more.
  //
  // Defaults to false, which compiles an annotated program to exactly what
  // it compiles to without its annotations.
  bool checkAnnotations;

} WrenConfiguration;

typedef enum
{
  WREN_RESULT_SUCCESS,
  WREN_RESULT_COMPILE_ERROR,
  WREN_RESULT_RUNTIME_ERROR
} WrenInterpretResult;

// The type of an object stored in a slot.
//
// This is not necessarily the object's *class*, but instead its low level
// representation type.
typedef enum
{
  WREN_TYPE_BOOL,
  WREN_TYPE_NUM,
  WREN_TYPE_FOREIGN,
  WREN_TYPE_LIST,
  WREN_TYPE_MAP,
  WREN_TYPE_NULL,
  WREN_TYPE_STRING,

  // The object is of a type that isn't accessible by the C API.
  WREN_TYPE_UNKNOWN
} WrenType;

// Get the current wren version number.
//
// Can be used to range checks over versions.
WREN_API int wrenGetVersionNumber();

// Initializes [configuration] with all of its default values.
//
// Call this before setting the particular fields you care about.
WREN_API void wrenInitConfiguration(WrenConfiguration* configuration);

// Creates a new Wren virtual machine using the given [configuration]. Wren
// will copy the configuration data, so the argument passed to this can be
// freed after calling this. If [configuration] is `NULL`, uses a default
// configuration.
WREN_API WrenVM* wrenNewVM(WrenConfiguration* configuration);

// Disposes of all resources is use by [vm], which was previously created by a
// call to [wrenNewVM].
WREN_API void wrenFreeVM(WrenVM* vm);

// Immediately run the garbage collector to free unused memory.
WREN_API void wrenCollectGarbage(WrenVM* vm);

// Runs [source], a string of Wren source code in a new fiber in [vm] in the
// context of resolved [module].
WREN_API WrenInterpretResult wrenInterpret(WrenVM* vm, const char* module,
                                  const char* source);

// Creates a handle that can be used to invoke a method with [signature] on
// using a receiver and arguments that are set up on the stack.
//
// This handle can be used repeatedly to directly invoke that method from C
// code using [wrenCall].
//
// When you are done with this handle, it must be released using
// [wrenReleaseHandle].
WREN_API WrenHandle* wrenMakeCallHandle(WrenVM* vm, const char* signature);

// Calls [method], using the receiver and arguments previously set up on the
// stack.
//
// [method] must have been created by a call to [wrenMakeCallHandle]. The
// arguments to the method must be already on the stack. The receiver should be
// in slot 0 with the remaining arguments following it, in order. It is an
// error if the number of arguments provided does not match the method's
// signature.
//
// After this returns, you can access the return value from slot 0 on the stack.
WREN_API WrenInterpretResult wrenCall(WrenVM* vm, WrenHandle* method);

// Releases the reference stored in [handle]. After calling this, [handle] can
// no longer be used.
WREN_API void wrenReleaseHandle(WrenVM* vm, WrenHandle* handle);

// The following functions are intended to be called from foreign methods or
// finalizers. The interface Wren provides to a foreign method is like a
// register machine: you are given a numbered array of slots that values can be
// read from and written to. Values always live in a slot (unless explicitly
// captured using wrenGetSlotHandle(), which ensures the garbage collector can
// find them.
//
// When your foreign function is called, you are given one slot for the receiver
// and each argument to the method. The receiver is in slot 0 and the arguments
// are in increasingly numbered slots after that. You are free to read and
// write to those slots as you want. If you want more slots to use as scratch
// space, you can call wrenEnsureSlots() to add more.
//
// When your function returns, every slot except slot zero is discarded and the
// value in slot zero is used as the return value of the method. If you don't
// store a return value in that slot yourself, it will retain its previous
// value, the receiver.
//
// While Wren is dynamically typed, C is not. This means the C interface has to
// support the various types of primitive values a Wren variable can hold: bool,
// double, string, etc. If we supported this for every operation in the C API,
// there would be a combinatorial explosion of functions, like "get a
// double-valued element from a list", "insert a string key and double value
// into a map", etc.
//
// To avoid that, the only way to convert to and from a raw C value is by going
// into and out of a slot. All other functions work with values already in a
// slot. So, to add an element to a list, you put the list in one slot, and the
// element in another. Then there is a single API function wrenInsertInList()
// that takes the element out of that slot and puts it into the list.
//
// The goal of this API is to be easy to use while not compromising performance.
// The latter means it does not do type or bounds checking at runtime except
// using assertions which are generally removed from release builds. C is an
// unsafe language, so it's up to you to be careful to use it correctly. In
// return, you get a very fast FFI.

// Returns the number of slots available to the current foreign method.
WREN_API int wrenGetSlotCount(WrenVM* vm);

// Ensures that the foreign method stack has at least [numSlots] available for
// use, growing the stack if needed.
//
// Does not shrink the stack if it has more than enough slots.
//
// It is an error to call this from a finalizer.
WREN_API void wrenEnsureSlots(WrenVM* vm, int numSlots);

// Gets the type of the object in [slot].
WREN_API WrenType wrenGetSlotType(WrenVM* vm, int slot);

// Reads a boolean value from [slot].
//
// It is an error to call this if the slot does not contain a boolean value.
WREN_API bool wrenGetSlotBool(WrenVM* vm, int slot);

// Reads a byte array from [slot].
//
// The memory for the returned string is owned by Wren. You can inspect it
// while in your foreign method, but cannot keep a pointer to it after the
// function returns, since the garbage collector may reclaim it.
//
// Returns a pointer to the first byte of the array and fill [length] with the
// number of bytes in the array.
//
// It is an error to call this if the slot does not contain a string.
WREN_API const char* wrenGetSlotBytes(WrenVM* vm, int slot, int* length);

// Reads a number from [slot].
//
// It is an error to call this if the slot does not contain a number.
WREN_API double wrenGetSlotDouble(WrenVM* vm, int slot);

// Reads a foreign object from [slot] and returns a pointer to the foreign data
// stored with it.
//
// It is an error to call this if the slot does not contain an instance of a
// foreign class.
WREN_API void* wrenGetSlotForeign(WrenVM* vm, int slot);

// Reads a string from [slot].
//
// The memory for the returned string is owned by Wren. You can inspect it
// while in your foreign method, but cannot keep a pointer to it after the
// function returns, since the garbage collector may reclaim it.
//
// It is an error to call this if the slot does not contain a string.
WREN_API const char* wrenGetSlotString(WrenVM* vm, int slot);

// Creates a handle for the value stored in [slot].
//
// This will prevent the object that is referred to from being garbage collected
// until the handle is released by calling [wrenReleaseHandle()].
WREN_API WrenHandle* wrenGetSlotHandle(WrenVM* vm, int slot);

// Stores the boolean [value] in [slot].
WREN_API void wrenSetSlotBool(WrenVM* vm, int slot, bool value);

// Stores the array [length] of [bytes] in [slot].
//
// The bytes are copied to a new string within Wren's heap, so you can free
// memory used by them after this is called.
WREN_API void wrenSetSlotBytes(WrenVM* vm, int slot, const char* bytes, size_t length);

// Stores the numeric [value] in [slot].
WREN_API void wrenSetSlotDouble(WrenVM* vm, int slot, double value);

// Creates a new instance of the foreign class stored in [classSlot] with [size]
// bytes of raw storage and places the resulting object in [slot].
//
// This does not invoke the foreign class's constructor on the new instance. If
// you need that to happen, call the constructor from Wren, which will then
// call the allocator foreign method. In there, call this to create the object
// and then the constructor will be invoked when the allocator returns.
//
// Returns a pointer to the foreign object's data.
WREN_API void* wrenSetSlotNewForeign(WrenVM* vm, int slot, int classSlot, size_t size);

// Stores a new empty list in [slot].
WREN_API void wrenSetSlotNewList(WrenVM* vm, int slot);

// Stores a new empty map in [slot].
WREN_API void wrenSetSlotNewMap(WrenVM* vm, int slot);

// Stores null in [slot].
WREN_API void wrenSetSlotNull(WrenVM* vm, int slot);

// Stores the string [text] in [slot].
//
// The [text] is copied to a new string within Wren's heap, so you can free
// memory used by it after this is called. The length is calculated using
// [strlen()]. If the string may contain any null bytes in the middle, then you
// should use [wrenSetSlotBytes()] instead.
WREN_API void wrenSetSlotString(WrenVM* vm, int slot, const char* text);

// Stores the value captured in [handle] in [slot].
//
// This does not release the handle for the value.
WREN_API void wrenSetSlotHandle(WrenVM* vm, int slot, WrenHandle* handle);

// Returns the number of elements in the list stored in [slot].
WREN_API int wrenGetListCount(WrenVM* vm, int slot);

// Reads element [index] from the list in [listSlot] and stores it in
// [elementSlot].
WREN_API void wrenGetListElement(WrenVM* vm, int listSlot, int index, int elementSlot);

// Sets the value stored at [index] in the list at [listSlot], 
// to the value from [elementSlot]. 
WREN_API void wrenSetListElement(WrenVM* vm, int listSlot, int index, int elementSlot);

// Takes the value stored at [elementSlot] and inserts it into the list stored
// at [listSlot] at [index].
//
// As in Wren, negative indexes can be used to insert from the end. To append
// an element, use `-1` for the index.
WREN_API void wrenInsertInList(WrenVM* vm, int listSlot, int index, int elementSlot);

// Returns the number of entries in the map stored in [slot].
WREN_API int wrenGetMapCount(WrenVM* vm, int slot);

// Returns true if the key in [keySlot] is found in the map placed in [mapSlot].
WREN_API bool wrenGetMapContainsKey(WrenVM* vm, int mapSlot, int keySlot);

// Retrieves a value with the key in [keySlot] from the map in [mapSlot] and
// stores it in [valueSlot].
WREN_API void wrenGetMapValue(WrenVM* vm, int mapSlot, int keySlot, int valueSlot);

// Takes the value stored at [valueSlot] and inserts it into the map stored
// at [mapSlot] with key [keySlot].
WREN_API void wrenSetMapValue(WrenVM* vm, int mapSlot, int keySlot, int valueSlot);

// Removes a value from the map in [mapSlot], with the key from [keySlot],
// and place it in [removedValueSlot]. If not found, [removedValueSlot] is
// set to null, the same behaviour as the Wren Map API.
WREN_API void wrenRemoveMapValue(WrenVM* vm, int mapSlot, int keySlot,
                        int removedValueSlot);

// Looks up the top level variable with [name] in resolved [module] and stores
// it in [slot].
WREN_API void wrenGetVariable(WrenVM* vm, const char* module, const char* name,
                     int slot);

// Looks up the top level variable with [name] in resolved [module], 
// returns false if not found. The module must be imported at the time, 
// use wrenHasModule to ensure that before calling.
WREN_API bool wrenHasVariable(WrenVM* vm, const char* module, const char* name);

// Returns true if [module] has been imported/resolved before, false if not.
WREN_API bool wrenHasModule(WrenVM* vm, const char* module);

// Sets the current fiber to be aborted, and uses the value in [slot] as the
// runtime error object.
WREN_API void wrenAbortFiber(WrenVM* vm, int slot);

// Returns the user data associated with the WrenVM.
WREN_API void* wrenGetUserData(WrenVM* vm);

// Sets user data associated with the WrenVM.
WREN_API void wrenSetUserData(WrenVM* vm, void* userData);

// Associates opaque embedder data with the Fn in [slot]. The VM neither owns
// nor traces this pointer; the embedder must keep it valid while it may be read.
// New functions have NULL data. Setting NULL removes the association.
// Returns true on success, or false without changing anything if the slot
// does not contain a function. The slot must still be a valid API slot.
WREN_API bool wrenSetFnUserData(WrenVM* vm, int slot, void* userData);

// Returns the innermost non-NULL Fn user data on the current call stack,
// including caller fibers, or NULL when none is present or Wren is not running.
// Untagged functions inherit the nearest tagged caller's data. Calls, returns,
// yields, transfers and caught errors use the VM's existing frame/fiber chain:
// this operation does not create a fiber, catch an error or change its trace.
// Valid from foreign methods and debugger/interrupt hooks. No allocation occurs.
WREN_API void* wrenGetCurrentFnUserData(WrenVM* vm);

// Makes the optional random module's `Random.new()` deterministic in [vm].
//
// From now on, each `Random.new()` with no seed seeds itself from [seed] and
// how many such Randoms [vm] has made since this call, instead of from the
// clock: the first gets the stream `Random.new(seed)` gets, and each later
// one a different stream. So two Randoms in one program differ, and the same
// program run again with the same seed draws the same numbers. A Random given
// a seed (`Random.new(n)`, `Random.new([...])`) is unaffected, and a VM that
// never calls this seeds from the clock as before.
WREN_API void wrenSetRandomSeed(WrenVM* vm, unsigned int seed);

// Debugging -------------------------------------------------------------------

// A function the VM calls before it executes the first instruction of a new
// source line: when the line changes, when a function starts, when a loop
// jumps back, and when execution switches to another fiber. Returning from a
// call to the rest of a line that already started does not call it again.
//
// [module] is the name of the module being executed, or NULL for the built-in
// core module. [line] is 1-based.
//
// While the hook runs, the stack inspection functions below describe the
// running fiber, and the slot API may be used after calling
// [wrenEnsureSlots]. The hook may call [wrenAbortFiber] to raise a runtime
// error at this line. It must not call [wrenCall] or [wrenInterpret].
typedef void (*WrenLineHookFn)(WrenVM* vm, const char* module, int line);

// Sets the line hook, or disables it when [hook] is NULL. With no hook
// installed the interpreter only tests for one after each instruction.
WREN_API void wrenSetLineHook(WrenVM* vm, WrenLineHookFn hook);

// A function the VM calls every so many loop iterations and function calls:
// see [wrenSetInterruptHook]. A program cannot run for long without reaching
// one, so an embedder can interrupt a runaway script from here.
//
// The hook has the same rules as a [WrenLineHookFn]: the stack inspection
// functions work, the slot API may be used after [wrenEnsureSlots], and it may
// call [wrenAbortFiber] to raise a runtime error in the running fiber. It may
// also install or remove the line hook, which takes effect at once. It must not
// call [wrenCall] or [wrenInterpret].
typedef void (*WrenInterruptFn)(WrenVM* vm);

// Calls [hook] after every [interval] loop iterations and function calls
// (counted together), in either interpreter loop, or disables it when [hook]
// is NULL. The count is kept even with no hook installed, so the interpreter
// pays for one decrement per iteration or call either way. [interval] must be
// positive.
WREN_API void wrenSetInterruptHook(WrenVM* vm, WrenInterruptFn hook,
                                   int interval);

// One call frame of the running fiber.
typedef struct
{
  // The module name, or NULL for the built-in core module.
  const char* module;

  // The function name, as it appears in stack traces.
  const char* function;

  // The 1-based line being executed in the frame.
  int line;
} WrenStackFrame;

// Returns the number of call frames in the running fiber and the fibers that
// called it. Only meaningful inside a line hook or a foreign method; returns
// 0 when no Wren code is executing.
WREN_API int wrenGetStackFrameCount(WrenVM* vm);

// Describes call frame [frame], where 0 is the innermost frame. Returns false
// if [frame] is out of range. The strings are owned by the VM and stay valid
// until the next call into it.
WREN_API bool wrenGetStackFrame(WrenVM* vm, int frame, WrenStackFrame* out);

// Returns the number of named variables visible in call frame [frame]: its
// local variables in scope at the current line (parameters included) and the
// variables it captured from enclosing functions.
WREN_API int wrenGetFrameVariableCount(WrenVM* vm, int frame);

// Stores the value of variable [index] of call frame [frame] in [slot] and
// returns its name, or returns NULL if either index is out of range. Locals
// come first, in declaration order, then captured variables.
WREN_API const char* wrenGetFrameVariable(WrenVM* vm, int frame, int index,
                                          int slot);

// Returns the number of top-level variables defined in resolved [module], or
// -1 if the module does not exist. Every module implicitly starts with the
// core module's classes.
WREN_API int wrenGetModuleVariableCount(WrenVM* vm, const char* module);

// Stores top-level variable [index] of resolved [module] in [slot] and returns
// its name, or returns NULL if [index] is out of range.
WREN_API const char* wrenGetModuleVariableAt(WrenVM* vm, const char* module,
                                             int index, int slot);

// Returns the name of the class of the value in [slot]. The string is owned
// by the VM and stays valid until the next call into it.
WREN_API const char* wrenGetSlotClassName(WrenVM* vm, int slot);

// Returns the number of fields of the instance in [slot], inherited ones
// included, or 0 if the slot does not hold an instance of a Wren class.
WREN_API int wrenGetInstanceFieldCount(WrenVM* vm, int slot);

// Stores field [index] of the instance in [slot] in [valueSlot] and returns
// its name ("_count"), or returns NULL if [index] is out of range. Inherited
// fields come first. The name is owned by the VM and stays valid until the
// next call into it.
WREN_API const char* wrenGetInstanceField(WrenVM* vm, int slot, int index,
                                          int valueSlot);

// Stores the key and value of entry [index] of the map in [mapSlot], in the
// map's iteration order, in [keySlot] and [valueSlot]. Returns false if
// [index] is out of range.
WREN_API bool wrenGetMapEntry(WrenVM* vm, int mapSlot, int index, int keySlot,
                              int valueSlot);

// A function the VM calls before an uncaught runtime error unwinds. A
// reporting fiber makes an error uncaught at its boundary even when an outer
// caller used `try` (see [wrenSetFiberReportsErrors]). The hook runs before
// anything unwinds, so stack inspection describes the failing call, with the
// innermost frame at the instruction that failed. [message] is the error if
// it is a string, else "[error object]".
//
// The hook has the rules of a [WrenLineHookFn]. When it returns, the error
// unwinds as usual, unless the hook moved execution with [wrenSetFrameLine]:
// then the error is discarded and the fiber continues there.
typedef void (*WrenErrorHookFn)(WrenVM* vm, const char* message);

// Sets the error hook, or disables it when [hook] is NULL.
WREN_API void wrenSetErrorHook(WrenVM* vm, WrenErrorHookFn hook);

// Marks the fiber in [slot] as reporting its errors (or clears the mark).
// [slot] must hold a fiber.
// An error that reaches a reporting fiber without being caught by a `try`
// inside it is handled as uncaught: the error hook runs even if a
// `try` sits further out, and errorFn receives the error and the failing
// fiber's stack trace.
// Only the reporting fiber and the fibers it called end; its caller resumes,
// and the `try` or `call` that ran it returns the error. A reporting fiber
// without a caller behaves as uncaught. If its caller continues,
// wrenInterpret or wrenCall returns WREN_RESULT_SUCCESS; errorFn is the only
// signal that the error was reported. An interrupt hook's wrenAbortFiber is
// reported by a marked fiber too. If the embedder needs to end the whole run,
// it must abort again when the caller continues (which can report again).
WREN_API void wrenSetFiberReportsErrors(WrenVM* vm, int slot, bool reports);

typedef enum
{
  // Execution continues at the start of the line.
  WREN_SET_LINE_SUCCESS,

  // Not called from a line hook or an error hook.
  WREN_SET_LINE_NOT_STOPPED,

  // No statement of the innermost frame's function starts on that line (a
  // blank line or a comment, the middle of a multi-line statement, another
  // function).
  WREN_SET_LINE_NO_STATEMENT,

  // A local variable in scope at that line is not in scope here: the line is
  // inside a block or loop the frame is not in.
  WREN_SET_LINE_OUT_OF_SCOPE
} WrenSetLineResult;

// Moves the stopped fiber's innermost frame to the first statement that
// starts on [line] of the same function, so it runs from there when the hook
// returns ("set next statement"). Only a line hook or an error hook may call
// it. The line hook is not called again for that line. Locals keep their
// values; any the frame leaves the scope of are discarded, and a variable a
// closure captured from them is closed.
//
// If the frame runs a method whose body [wrenReplaceMethods] has replaced
// since the call began, [line] may also be a line of the new body: the frame
// then continues in the new body from there ("edit the line and run it
// again"). Each local in scope at that line must be in scope now under the
// same name in the same slot.
WREN_API WrenSetLineResult wrenSetFrameLine(WrenVM* vm, int line);

// Like [wrenInterpret], from inside a line hook or an error hook: runs
// [source] in [module] on a new fiber while the stopped fiber waits, then
// returns to the hook. The line and error hooks are not called while it
// runs; the interrupt hook is. Errors are reported as [wrenInterpret]
// reports them. Returns WREN_RESULT_RUNTIME_ERROR at once outside a hook.
WREN_API WrenInterpretResult wrenInterpretInHook(WrenVM* vm,
                                                 const char* module,
                                                 const char* source);

// From inside a line hook or an error hook, compiles and runs [source] in the
// scope of call frame [frame] (0 is the innermost): its local variables, the
// variables it captured, and, in a method, `this`, the fields of the class
// defining the method and implicit calls on `this`. Other names are the
// frame's module variables. Assigning a local changes the frame's variable.
//
// If [isExpression] is true, [source] is one expression and its value is
// stored in [slot]. Otherwise it is a series of statements and [slot]
// receives null. Nothing is reported to the error callback: on a compile
// error, [slot] holds the message; on a runtime error, the error value.
//
// The code runs as [wrenInterpretInHook] runs it. Any method it calls really
// runs, side effects included.
WREN_API WrenInterpretResult wrenEvaluateInFrame(WrenVM* vm, int frame,
                                                 const char* source,
                                                 bool isExpression, int slot);

// Live code replacement ---------------------------------------------------------

typedef enum
{
  // The methods were replaced.
  WREN_REPLACE_SUCCESS,

  // [module] is not loaded, or one of the names is not a class defined in it.
  WREN_REPLACE_NOT_FOUND,

  // The two names are the same class, or one of them is a foreign class.
  WREN_REPLACE_UNSUPPORTED,

  // The classes have different superclasses.
  WREN_REPLACE_SUPERCLASS_CHANGED,

  // The classes declare different fields: added, removed, renamed, or first
  // used in a different order (a field's index is the order of its first use).
  WREN_REPLACE_FIELDS_CHANGED,

  // The target class defines a method the source class does not. This
  // includes a method whose arity changed, which is a different signature.
  WREN_REPLACE_METHOD_REMOVED
} WrenReplaceResult;

// Replaces the method bodies of class [target] with those of class [source],
// both top-level variables of resolved [module]. Instances of [target] and of
// its subclasses keep their fields and start calling the new methods at once;
// a call that is already running keeps executing the old body until it
// returns. Compile the replacement as a new class in the same module, with
// the same superclass, so its methods see the same module variables.
//
// Every method [source] defines itself, instance and static, replaces
// [target]'s; methods [source] adds are added. A subclass of [target] that
// inherited a replaced method gets the new one, and one that overrides it
// keeps its override. Static fields (`__name`) keep their values: a new method
// that uses a static field [target] already has shares it.
//
// Nothing changes unless the result is WREN_REPLACE_SUCCESS. When the result
// is WREN_REPLACE_FIELDS_CHANGED or WREN_REPLACE_METHOD_REMOVED and [detail] is
// not NULL, it is set to a VM-owned string naming the first field or method
// signature that differs (for example "_count" or "update(_)"), valid until the
// next call into the VM.
//
// Foreign methods in [source] are bound under [source]'s class name.
WREN_API WrenReplaceResult wrenReplaceMethods(WrenVM* vm, const char* module,
                                              const char* target,
                                              const char* source,
                                              const char** detail);

#endif
