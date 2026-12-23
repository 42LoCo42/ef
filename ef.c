#pragma once

/** ef - extra functions (for C)
This is a header-only, single-file support library for C
which includes many useful utility functions and data structures.

You can use it in your project in two different ways:

1. Copy it into your codebase and compile it
   together with your other source files

2. Include it from anywhere (e.g. your system's standard include path)
   and define EF_IMPLEMENTATION in front of a *single* inclusion site
   (users of STB-style libraries will be familiar with this scheme)

Modules included in this version of ef:
- Short numerics (int -> i32, …)
- Various small helper macros & functions
- Printf boolean support (format specifier '%B')
- Environment variable helper (ef_env)
- Logging system (ef_log, ef_<level>)
- Log-and-abort (ef_die, ef_diex)
- Conditional breakpoints & backtraces (ef_breakpoint)
- Resource cleanup (ef_free, ef_auto_free, …)
- Block defer (ef_defer)
- Dynamic arrays (ef_list_new, …)
- Hash maps (ef_map_new, …)
- Command line flag parser (ef_flag_<kind>, ef_flag_parse)
- Comand execution (ef_cmd_run, …)

This software is released into the public domain.
For more information, see the end of this file.
*/

////////////////////////////////////////////////////////////////////////////////

/** Short numerics
Short, Rust-style names for numeric types.

EF provides both signed (prefix 'i') and unsigned (prefix 'u')
integers of 8, 16, 32, 64 and 128 bits
as well as 32- and 64-bit floating point numbers (prefix 'f').
*/

#include <stdint.h>

typedef int8_t  i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

__extension__ typedef __int128 i128;

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

__extension__ typedef unsigned __int128 u128;

typedef float  f32;
typedef double f64;

////////////////////////////////////////////////////////////////////////////////

/** Various small helper macros & functions */

#include <stddef.h>

/** Array length */
#define ef_arrlen(x) (sizeof(x) / sizeof(*(x)))

/** Macro symbol concatenation */
#define ef_concat(a, b) ef_concat1(a, b)
#define ef_concat1(a, b) a##b

/** Helper for a single optional macro argument
Call this as ef_pick##__VA_OPT__(1)(<default value>, __VA_ARGS__)
to return either the first vararg or <default value>. */
#define ef_pick(x, _) x
#define ef_pick1(_, x) x

/** Block expression */
#define ef_expr(...) __extension__({__VA_ARGS__})

/** Define constructor & destructor functions */
#define ef_init static void __attribute__((constructor)) ef_concat(ef_init, __LINE__)(void)
#define ef_fini static void __attribute__((destructor)) ef_concat(ef_fini, __LINE__)(void)

/** Dummy var that triggers a cleanup function */
#define ef_cleanup(f, ...)                    \
	__attribute__((cleanup(f)))               \
	ef_pick##__VA_OPT__(1)(bool, __VA_ARGS__) \
		ef_concat(_ef_cleanup, __LINE__)

/** Zero-initialisation helper */
void* ef_zalloc(size_t size);

/** Return true if two strings are equal */
bool ef_streq(const char* s1, const char* s2);

/** Check if string has prefix */
bool ef_strpfx(const char* str, const char* pfx);

////////////////////////////////////////////////////////////////////////////////

/** Environment variable helper
ef_env returns the value of the requested environment variable if it is set to a
non-empty string, otherwise it returns the optional second parameter or NULL.

Examples:
	char* user = ef_env("USER");
	char* home = ef_env("HOME", "/homeless-shelter");
*/

#define ef_env(name, ...) _ef_env((name), ef_pick##__VA_OPT__(1)(NULL, __VA_ARGS__))
char* _ef_env(const char* name, char* val);

////////////////////////////////////////////////////////////////////////////////

/** Logging system
In most circumstances, just call ef_<level>(fmt, ...).
Additionally, ef_log(EF_LL_<LEVEL>, fmt, ...) is provided
if you need to define the log level programmatically.

Available log levels are:
- 'note' (level 0; for debug messages; default log level in debug builds)
- 'info' (level 1; for success; default log level in release builds)
- 'warn' (level 2; for non-critical failure)
- 'fail' (level 3; for critical failure; also used by ef_die)

The minimum log level can be controlled by setting the environment variable
EF_LOG to a (case-insensitive) name of a log level, its corresponding numeric
value or one of -1, 'false' or 'no' to disable logging entirely.

Every log line has the format:
[LEVEL] [YYYY-MM-DD hh:mm:ss] file:line: func: <fmt...>
The timestamp can be changed by setting the environment variable EF_LOG_TS
to a valid format string as defined by strftime(3).

Examples:
	ef_info("the answer is %d", 6 * 7);
	ef_log(EF_LL_FAIL, "oh no!");
*/

typedef struct {
	char*       file;
	size_t      line;
	const char* func;
} EF_Loc;

extern __thread EF_Loc ef_tmp_loc;

void ef_tmp_loc_reset(bool* ok);

#define ef_loc(...) ef_expr(              \
	ef_cleanup(ef_tmp_loc_reset) =        \
		ef_tmp_loc.file == NULL           \
			? (                           \
				  ef_tmp_loc = (EF_Loc) { \
					  .file = __FILE__,   \
					  .line = __LINE__,   \
					  .func = __func__,   \
				  },                      \
				  true                    \
			  )                           \
			: false;                      \
	__VA_ARGS__                           \
)

#define EF_LOGLEVELS \
	X(NOTE, 37)      \
	X(INFO, 32)      \
	X(WARN, 33)      \
	X(FAIL, 31)

typedef enum {
#define X(x, _) EF_LL_##x,
	EF_LOGLEVELS EF_LL_Count,
#undef X
} EF_LogLevel;

#define ef_log(level, fmt, ...) _ef_log(              \
	(level), (EF_Loc) {__FILE__, __LINE__, __func__}, \
	fmt __VA_OPT__(, ) __VA_ARGS__                    \
)

#define ef_note(...) ef_log(EF_LL_NOTE, __VA_ARGS__)
#define ef_info(...) ef_log(EF_LL_INFO, __VA_ARGS__)
#define ef_warn(...) ef_log(EF_LL_WARN, __VA_ARGS__)
#define ef_fail(...) ef_log(EF_LL_FAIL, __VA_ARGS__)

__attribute__((format(printf, 3, 4))) void _ef_log(
	EF_LogLevel level, EF_Loc loc, const char* fmt, ...
);

////////////////////////////////////////////////////////////////////////////////

/** Log-and-abort
Both ef_die and ef_diex forward their args to ef_fail.
ef_die additionally appends the message and symbol corresponding to
the current errno.

Examples:
	// appends current errno, e.g. "No such file or directory (ENOENT)"
	int fd = open("foo", O_RDONLY);
	if(fd < 0) ef_die("failed to open foo");

	// doesn't append current error
	if(!someCondition()) ef_diex("something bad happened");
*/

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define ef_die(fmt, ...)                                \
	do {                                                \
		const char* strerrorname_np(int errnum);        \
		ef_fail(                                        \
			fmt ": %s (%s)" __VA_OPT__(, ) __VA_ARGS__, \
			strerror(errno),                            \
			strerrorname_np(errno)                      \
		);                                              \
		exit(1);                                        \
	} while(0)

#define ef_diex(fmt, ...)                        \
	do {                                         \
		ef_fail(fmt __VA_OPT__(, ) __VA_ARGS__); \
		exit(1);                                 \
	} while(0)

////////////////////////////////////////////////////////////////////////////////

/** Conditional breakpoints & backtraces
ef_breakpoint will emit a debug trap (interrupt 3 aka SIGTRAP)
if and only if all of the following conditions hold:

- The program is built in debug mode (NDEBUG is not defined)

- It is being executed by a debugger/tracer (/proc/self/status: TracerPid != 0)

- The debugger is not listed in the environment variable EF_BREAKPOINT_IGNORE,
  which is a comma-separated list of command names according to
  proc_pid_comm(5). By default, strace is ignored.

If the program is not being executed by a debugger,
GDB will be used to print the backtrace of the current location.

If the program is built in release mode, all calls to ef_breakpoint
and its supporting logic will be a no-op (introduce no extra code).
*/

#include <stdbool.h>

#ifdef NDEBUG
#define ef_breakpoint()
#else
extern bool ef_in_debugger;

#define ef_breakpoint() ef_loc(  \
	if(ef_in_debugger) {         \
		__asm__("int3");         \
	} else {                     \
		void ef_backtrace(void); \
		ef_backtrace();          \
	}                            \
)
#endif

////////////////////////////////////////////////////////////////////////////////

/** Resource cleanup
These macros come in pairs of immediate & deferred cleanup of a resource,
whereas the latter are variable declaration modifiers.
They deinitialize their respective resource and set the variable
to an invalid value, like NULL for pointers or -1 for file descriptors.

Currently implemented:
- ef_free: for heap allocations
- ef_str_free: frees writable strings only and ignores literals
- ef_list_free: for EF lists (allocated with ef_list_new)
- ef_map_free: for EF maps (allocated with ef_map_new)
- ef_close: for kernel file descriptors (int)
- ef_fclose: for POSIX file objects (FILE*)

Examples:
	void* mem = malloc(1024);
	ef_free(mem);
	// mem was freed & is now NULL

	ef_auto_free void* mem = malloc(1024);
	// mem will be freed at scope exit
*/

#include <stdio.h>

#define ef_free(val) _ef_free(&(val))
#define ef_auto_free __attribute__((cleanup(_ef_free)))
void _ef_free(void* val);

#define ef_str_free(val) _ef_str_free(&(val))
#define ef_auto_str_free __attribute__((cleanup(_ef_str_free)))
void _ef_str_free(char** val);

#define ef_list_free(val) _ef_list_free(&(val))
#define ef_auto_list_free __attribute__((cleanup(_ef_list_free)))
void _ef_list_free(void* val);

#define ef_map_free(val) _ef_map_free(&(val))
#define ef_auto_map_free __attribute__((cleanup(_ef_map_free)))
void _ef_map_free(void* val);

#define ef_cmd_free(val) _ef_cmd_free(&(val))
#define ef_auto_cmd_free __attribute__((cleanup(_ef_cmd_free)))
void _ef_cmd_free(void* val);

#define ef_cmd_async_free(val) _ef_cmd_async_free(&(val))
#define ef_auto_cmd_async_free __attribute__((cleanup(_ef_cmd_async_free)))
void _ef_cmd_async_free(void* val);

#define ef_close(val) _ef_close(&(val))
#define ef_auto_close __attribute__((cleanup(_ef_close)))
void _ef_close(int* val);

#define ef_fclose(val) _ef_fclose(&(val))
#define ef_auto_fclose __attribute__((cleanup(_ef_fclose)))
void _ef_fclose(FILE** val);

////////////////////////////////////////////////////////////////////////////////

/** Block defer
Pass statements to ef_defer to execute them once the current scope is exited.
Seperate defers execute in reverse registration order, so last-to-first.
They can also capture variables in their scope.

When compiling with clang, this module requires the compiler flags
'-fblocks' and '-lBlocksRuntime' to be passed.
Alternatively, define EF_NO_DEFER if you don't want to use defer.

Examples:
	ef_defer {
		ef_info("hi from defer!");
	};
*/

// clang-format off
#if EF_NO_DEFER
#elif EF_LSP
	#define ef_defer while(0)
#elif __clang__
	void ef_call_defer(void (^*blk)(void));

	#define ef_defer               \
		__attribute__((            \
			cleanup(ef_call_defer) \
		)) void (^ef_concat(_ef_defer, __LINE__))(void) = ^
#elif __GNUC__
	#define ef_defer ef_defer1(ef_concat(_ef_defer, __LINE__))
	#define ef_defer1(f)                  \
		__extension__ auto void f(void*); \
		ef_cleanup(f);                    \
		__extension__ void f(void*)
#else
	#error "ef_defer: unsupported compiler; need gcc or clang!"
#endif
// clang-format on

////////////////////////////////////////////////////////////////////////////////

/** Dynamic arrays
ef_list_new(type, name): Create a new list 'type* name'
Its initial capacity will be EF_LIST_INIT, by default 256.
If you define EF_LIST_ZERO, it will also be zero-initialised.

ef_list_init(name): Initialize a list in the existing variable 'name'.
Works like ef_list_new and is useful for when the variable is e.g.
a struct field or an item of another collection.

ef_list_grow(name): Double the list's capacity until it fits the length.
As with list creation, if EF_LIST_ZERO is defined,
the newly allocated region will be zero-initialised.

ef_list_ets(name)
ef_list_cap(name)
ef_list_len(name)
Access a list's element type size, capacity or length.
These are lvalues, meaning you can assign to & read from them.
However, you should only ever assign to length & then immediately
call ef_list_grow; everything else can mess up the list!

ef_list_hdr(name): Access the header of the list.

ef_list_get(name, i): Get the value of the i'th element of the list.
You can also take the address of the result or assign to it.

ef_list_last(name): Get the value of the last element of the list.
You can also take the address of the result or assign to it.

ef_list_put(name, val)
ef_list_put_many(name, vals, count)
Add one or multiple values to the end of the list.
Returns the address of the element(s) just added.

ef_list_pop(name): Pop the last element off the list.
Returns the value of the element just popped.

ef_list_ins(name, i, val)
ef_list_ins_many(name, i, vals, count)
Insert one or multiple values into the list.
Moves everything after position 'i' to the right.
'i' can be equal to the list's length, the value is then appended.
Returns the address of the element(s) just inserted.

ef_list_del(name, i): Delete an element from the list.
Moves everything after position 'i' to the left.
Returns the value of the element just deleted.

ef_list_swp(name, i): Swap-and-pop the last -> i'th element of the list.
Returns the value of the previous i'th element.

ef_list_for(name, i?) { body... }: Iterate over a list.
The name of the iteration parameter is optional and defaults to 'i'.

ef_list_lp(name): Pass length and pointer as arguments.
ef_list_pl(name): Pass pointer and length as arguments.

EF_LIST_STATS: If this macro is defined, expose the statistics interface:
	ef_list_reallocs(name): Return the number of reallocations done on this list.
NOTE: This is an implementation macro which controls how EF is compiled.
This means you must define it globally (add '-DEF_LIST_STATS' to your cflags).
Furthermore, it will be automatically enabled in debug mode.
*/

#ifndef EF_LIST_INIT
#define EF_LIST_INIT 256
#endif

#ifdef EF_LIST_ZERO
#define ef_list_zero true
#else
#define ef_list_zero false
#endif

#if !defined(NDEBUG) && !defined(EF_LIST_STATS)
#define EF_LIST_STATS
#endif

typedef struct {
	size_t ets; // element type size
	size_t cap;
	size_t len;

#ifdef EF_LIST_STATS
	size_t reallocs;
#endif
} EF_List_Hdr;

#define ef_list_bounds(...) ef_loc(_ef_list_bounds(__VA_ARGS__);)
void _ef_list_bounds(size_t i, size_t len);

EF_List_Hdr* ef_list_hdr(void* ptr);
#define ef_list_ets(ptr) ef_list_hdr(ptr)->ets
#define ef_list_cap(ptr) ef_list_hdr(ptr)->cap
#define ef_list_len(ptr) ef_list_hdr(ptr)->len

#ifdef EF_LIST_STATS
size_t ef_list_reallocs(void* ptr);
#endif

#define ef_list_init(name)                                       \
	name = ef_loc(                                               \
		_ef_list_new(sizeof(*name), EF_LIST_INIT, ef_list_zero); \
	)

#define ef_list_new(type, name) type* ef_list_init(name)
void* _ef_list_new(size_t ets, size_t cap, bool zero);

#define ef_list_grow(ptr) ef_loc(                 \
	_ef_list_grow((void**) &(ptr), ef_list_zero); \
)
void _ef_list_grow(void** ptr, bool zero);

#define ef_list_get(ptr, i) ((ptr)[ef_loc(_ef_list_get((ptr), (i));)])
size_t _ef_list_get(void* ptr, size_t i);

#define ef_list_last(ptr) ((ptr)[ef_list_len(ptr) - 1])

#define ef_list_put(ptr, val) ef_loc( \
	typeof(ptr) el = _ef_list_put(    \
		(void**) &(ptr), 1            \
	);                                \
	*el = (val); el;                  \
)
#define ef_list_put_many(ptr, src, len) ef_loc( \
	typeof(ptr) dst = _ef_list_put(             \
		(void**) &(ptr), (len)                  \
	);                                          \
	size_t ets = ef_list_ets(ptr);              \
	memcpy(dst, (src), ets * (len));            \
)
void* _ef_list_put(void** ptr, size_t n);

#define ef_list_pop(ptr) ef_loc(        \
	*((typeof(ptr)) _ef_list_pop(ptr)); \
)
void* _ef_list_pop(void* ptr);

#define ef_list_ins(ptr, i, val) ef_loc( \
	typeof(ptr) el = _ef_list_ins(       \
		(void**) &(ptr), 1, (i)          \
	);                                   \
	*el = (val); el;                     \
)
#define ef_list_ins_many(ptr, i, src, len) ef_loc( \
	typeof(ptr) dst = _ef_list_ins(                \
		(void**) &(ptr), (len), (i)                \
	);                                             \
	size_t ets = ef_list_ets(ptr);                 \
	memcpy(dst, (src), ets * (len));               \
)
void* _ef_list_ins(void** ptr, size_t n, size_t i);

#define ef_list_del(ptr, i) ef_loc(            \
	*((typeof(ptr)) _ef_list_del((ptr), (i))); \
)
void* _ef_list_del(void* ptr, size_t i);

#define ef_list_swp(ptr, i) ef_loc(            \
	*((typeof(ptr)) _ef_list_swp((ptr), (i))); \
)
void* _ef_list_swp(void* ptr, size_t i);

#define ef_list_for(ptr, ...) ef_list_for1((ptr), ef_pick##__VA_OPT__(1)(i, __VA_ARGS__))
#define ef_list_for1(ptr, i) for(size_t i = 0; i < ef_list_len(ptr); i++)

#define ef_list_lp(ptr) ef_list_len(ptr), (ptr)
#define ef_list_pl(ptr) (ptr), ef_list_len(ptr)

////////////////////////////////////////////////////////////////////////////////

/** Hash maps
ef_key_impl(type) { ef_key(it->key, it->keylen); }
Implement default key extraction for a type (function 'ef_key_<type>').
This needs to be done in order to make the type hashable.
You will be given a 'type* it' of which you have to return the key
using ef_key(<pointer to key data>, <length of key data>).

EF_Key fooKey(Foo* it) { ef_key(it->key, it->keylen); }
You can also define custom key extractors which you can use with ef_map_init.

ef_map_new(type, name): Create a new hash map 'type* name'.
It will use the default key extraction function for your type.

ef_map_init(name, key): Initialize a hash map in the existing variable 'name'.
Here, you can pass your custom key extraction function too.

ef_map_get(name, ...): Query an element's address by key.
The varargs are struct initializers for an object of your map's type.
This object serves both as the key holder (it will be passed to the map's
key extraction function, so you must at least initialize a valid key)
and as the default value for new map elements (with other fields zeroed).
In particular, this means that you *don't* have to manually set the key
on newly inserted elements *and* have control over their initial values.

EF_MAP_STATS: If this macro is defined, expose the statistics interface:
	ef_map_collisions(name): Return the collision count.
	ef_map_load(name): Return the number of unique items.
	ef_map_load_factor(name): Return the load factor (load/slots).
	ef_map_max_slot_len(name): Return the length of the biggest.
NOTE: This is an implementation macro which controls how EF is compiled.
This means you must define it globally (add '-DEF_MAP_STATS' to your cflags).
Furthermore, it will be automatically enabled in debug mode.

Implementation details:
- hash function: fnv1a (64 bit)
- slot count: 8192 (configurable by settting EF_MAP_INIT)
- no resizing/rehashing
- each slot is a dynamic array of colliding elements

Example:
	typedef struct {
		i64 key;
		char* value;
	} Foo;

	ef_key_impl(Foo) {
		ef_key(&it->key, sizeof(it->key));
	}

	ef_map_new(Foo, map);
	Foo* foo = ef_map_get(map, .key = 42, .value = "initial");
	ef_info("foo's value is '%s'", foo->value);
*/

#ifndef EF_MAP_INIT
#define EF_MAP_INIT (1 << 13)
#endif

#if !defined(NDEBUG) && !defined(EF_MAP_STATS)
#define EF_MAP_STATS
#endif

u64 ef_fnv1a(const void* data, size_t len);

typedef struct {
	void*  ptr;
	size_t len;
} EF_Key;

#define ef_key(ptr, len) return ((EF_Key) {(ptr), (len)})
#define ef_key_impl(type) EF_Key ef_key_##type(type* it)

typedef EF_Key (*EF_GetKey)(void*);

typedef struct {
	size_t    ets;
	EF_GetKey key;
	void**    ptr;

#ifdef EF_MAP_STATS
	size_t collisions;
	size_t load;
	size_t max_slot_len;
#endif
} EF_Map;

#define ef_map_ptr(map) _ef_map_ptr((EF_Map*) (map))
void** _ef_map_ptr(EF_Map* map);

#ifdef EF_MAP_STATS
#define ef_map_collisions(map) _ef_map_collisions((EF_Map*) map)
size_t _ef_map_collisions(EF_Map* map);

#define ef_map_load(map) _ef_map_load((EF_Map*) map)
size_t _ef_map_load(EF_Map* map);

#define ef_map_load_factor(map) _ef_map_load_factor((EF_Map*) map)
double _ef_map_load_factor(EF_Map* map);

#define ef_map_max_slot_len(map) _ef_map_max_slot_len((EF_Map*) map)
size_t _ef_map_max_slot_len(EF_Map* map);
#endif

#define ef_map_init(name, key)                 \
	name = ef_loc(                             \
		(void*) _ef_map_new(                   \
			sizeof(*name),                     \
			__extension__(                     \
				(EF_Key (*)(void*))(void*) key \
			),                                 \
			EF_MAP_INIT                        \
		);                                     \
	)

#define ef_map_new(type, name) type* ef_map_init(name, ef_key_##type)
EF_Map* _ef_map_new(size_t ets, EF_Key (*key)(void*), size_t slots);

#define ef_map_get(ptr, ...) ef_loc(         \
	typeof(*(ptr)) init = {__VA_ARGS__};     \
	typeof(ptr)    el =                      \
		_ef_map_get((EF_Map*) (ptr), &init); \
	if(*((u8*) el) == 0)(*el) = init;        \
	el;                                      \
)
void* _ef_map_get(EF_Map* map, void* needle);

////////////////////////////////////////////////////////////////////////////////

/** Command line flag parser
This is a command line flag parser that handles both short and long flags
(one and two leading dashes respectively), sets default values
and can print a fancy program help page as well as the version.

ef_flag_<kind>(
	name,
	default value (depends on kind),
	description (string),
	short flag name (char) or 0,
	long flag names... (strings)
): Register a flag.

This will create a local variable 'type name' (type depends on the flag kind).
If you do not want a short flag name, pass 0 instead.
You can also set an arbitrary amount of long flag names.

For booleans, each long flag name also generates a corresponding "no-flag"
by prepending 'no-' to the flag name. No-flags turn off their associated boolean
and can be used to undo the effect of a previous flag or default value of 'true'.

Support flag kinds are:
- bool
- int
- uint
- float
- string
- action (see below)

If 'kind' is 'action', omit the default value: action flags can only be set.
The action flags '--help' and '--version' are automatically generated.

ef_flag_command(
	name,
	description (string),
	flag name (string),
	other flag statements...
): Register a subcommand.
The other flag statements will register their flags/commands in this subcommand
while their variables are all available at the top level.
Check whether to run a subcommand's logic by querying <name>.run.
It is your responsibility to only use flag variables of a subcommand
when it is run,  because their values are otherwise undefined.

ef_flag_rest(name): Enable the rest list.
Any arguments not starting with a '-' will be collected into it
(this includes arguments after the flag terminator '--',
which are otherwise ignored). The list is called 'ef_flag_rest_list'
and can be used with ef_list functions.
'name' will be the indicator for the rest array in '--help' output:
A name of "FILE" will render as "[FILE]..." in the usage.

ef_flag_parse(): Run the flag parser.
Call this function after defining all of your flags.
It will crash on unknown flags and missing arguments,
so don't worry about error checking.
If parsing is successful, your values will now have been populated.
This also updates argc and argv such that they refer to any additional args
that have been passed after a '--'.

Examples:
	// Registers flags '-i' and '--int' that set 'ival'; its default value is 42
	ef_flag_int(ival, 42, "Example integer", 'i', "int");
	ef_info("ival = %ld", ival);

	// Registers the subcommand 'foo' and in it, the action '--frobnicate'
	ef_flag_command(
		fooMode, "Turns on Foo Mode™", "foo",
		ef_flag_action(frob, "Frobnicate the world!", 0, "frobnicate");
	);

	// Runs the flag parser and queries our previously defined flags
	ef_flag_parse();
	ef_info("ival = %ld", ival);
	ef_info("in foo mode? %B", fooMode.run);
	if(fooMode.run) ef_info("frobnicate? %B", frob);
*/

#define EF_FLAG_KINDS_NORMAL \
	X(Bool, bool, 0, "B")    \
	X(Int, i64, 1, "ld")     \
	X(UInt, u64, 1, "lu")    \
	X(Float, f64, 1, "f")    \
	X(String, char*, 1, "s")

#define EF_FLAG_KINDS_SPECIAL \
	X(Action, bool, 0, "B")   \
	X(Command, EF_Flag_Command, 0, "")

#define EF_FLAG_KINDS_ALL \
	EF_FLAG_KINDS_NORMAL  \
	EF_FLAG_KINDS_SPECIAL

typedef enum {
#define X(kind, type, args, _) EF_Flag_Kind_##kind,
	EF_FLAG_KINDS_ALL
#undef X
} EF_Flag_Kind;

typedef struct {
	bool            run;
	struct EF_Flag* flags;
} EF_Flag_Command;

typedef struct EF_Flag {
	EF_Flag_Kind kind;

	char*  desc;
	char   sflg;  // short flag (-x)
	char** lflgs; // long flags (--example, ...)

	size_t args;
	void (*exec)(struct EF_Flag* flag, char* arg, char** args);

	EF_Loc loc;

	union {
#define X(kind, type, args, _) \
	struct {                   \
		type* ptr;             \
		type  def;             \
	} kind;
		EF_FLAG_KINDS_ALL
#undef X
	};
} EF_Flag;

extern EF_Flag** ef_flag_stack;
#define ef_flags ef_list_last(ef_flag_stack)
#define ef_flag_last ef_list_last(ef_flags)

extern char*  ef_flag_rest_name;
extern char** ef_flag_rest_list;

#define ef_flag_rest(name) ef_loc(   \
	ef_flag_rest_name = name;        \
	ef_list_init(ef_flag_rest_list); \
)

extern int    ef_argc;
extern char** ef_argv;

#define ef_flag_bool(...) ef_flag_init(ef_loc, Bool, bool, __VA_ARGS__)
#define ef_flag_int(...) ef_flag_init(ef_loc, Int, i64, __VA_ARGS__)
#define ef_flag_uint(...) ef_flag_init(ef_loc, UInt, u64, __VA_ARGS__)
#define ef_flag_float(...) ef_flag_init(ef_loc, Float, f64, __VA_ARGS__)
#define ef_flag_string(...) ef_flag_init(ef_loc, String, char*, __VA_ARGS__)
#define ef_flag_action(name, ...) ef_flag_init(ef_loc, Action, bool, name, false, __VA_ARGS__)

#define ef_flag_command(name, desc, cmd, ...)                                \
	ef_flag_init(ef_loc, Command, EF_Flag_Command, name, {0}, desc, 0, cmd); \
	ef_loc(ef_flag_init_command(&ef_flag_last.Command.def););                \
	__VA_ARGS__                                                              \
	_ef_list_pop(ef_flag_stack)
void ef_flag_init_command(EF_Flag_Command* cmd);

#define ef_flag_init(fn, kind, type, name, _def, desc, sflg, ...)            \
	type name;                                                               \
	fn(                                                                      \
		EF_Flag flag = _ef_flag_init(                                        \
			EF_Flag_Kind_##kind, desc, sflg, __VA_ARGS__ __VA_OPT__(, ) NULL \
		);                                                                   \
		flag.loc  = ef_tmp_loc;                                              \
		flag.kind = (typeof(flag.kind)) {                                    \
			.ptr = &name,                                                    \
			.def = _def,                                                     \
		};                                                                   \
		*((EF_Flag*) _ef_list_put((void*) &ef_flags, 1)) = flag;             \
	)
EF_Flag _ef_flag_init(EF_Flag_Kind kind, char* desc, char sflg, ...);

#define ef_flag_parse() ef_loc(                                    \
	ef_argc = argc;                                                \
	ef_argv = argv;                                                \
	if(argc-- < 1) ef_diex("program called with zero arguments!"); \
	argv++;                                                        \
	_ef_flag_parse(ef_flags, &argc, &argv);                        \
)
void _ef_flag_parse(EF_Flag* flags, int* argc, char*** argv);

[[noreturn]] void ef_flag_help(EF_Flag* flags);
[[noreturn]] void ef_flag_version(void);

////////////////////////////////////////////////////////////////////////////////

/** Command execution
ef_cmd_new(name, cmd...): Create a new command in variable 'name'.
It will be automatically freed when the current scope exits.
The variadic arguments are the commandline with the first argument
being equal to the binary to be executed (like the shell does it),
but see the 'verbatim' argument to ef_cmd_run.
There is no need to finish the arguments with NULL.

ef_cmd_init(name, cmd...): Initialize the command in variable 'name'.
Works exactly like ef_cmd_new except that you control the variable declaration.

ef_cmd_args(name, args...): Append more arguments to the command in 'name'.
Like in ef_cmd_new, there is no need to finish the arguments with NULL.

ef_cmd_run(name, ...): Run a command.
This function accepts optional keyword arguments:
	ef_cmd_async_new(async); ef_cmd_run(name, .async = &async);
	Run the command asynchronously.
	Instead of waiting for the command to finish, add it to the async group.
	After dispatching a number of commands on the same group,
	run ef_cmd_wait(async) to wait for them all to finish.
	The async group can then be reused.

	ef_cmd_run(name, .verbatim = true): Act like execve.
	In this mode, the second argument given to ef_cmd_new will become argv[0],
	enabling you to run multicall binaries like busybox:
	ef_cmd_new(cmd, "busybox", "sleep", "1");
	ef_cmd_run(cmd, .verbatim = true); // runs busybox with argv ["sleep", "1"]

	ef_cmd_run(name, ef_cmd_io(statements...)): Set up command IO.
	Explanation of the various IO statements follows.

	ef_cmd_io_pipe_recv(pvar, cvar)
	ef_cmd_io_pipe_send(pvar, cvar)
	Set up a pipe between parent and child process,
	storing the pipe descriptors in 'pvar' and 'cvar'.
	'Recv' stores the read end in 'pvar' and the write end in 'cvar'.
	'Send' stores the write end in 'pvar' and the read end in 'cvar'.
	Both 'pvar' and 'cvar' can be variable names or declarations,
	the latter of which exist only in the surrounding 'ef_cmd_io' block.

	ef_cmd_io_data_send(buf, len, cvar)
	ef_cmd_io_data_recv(buf, cvar)
	Set up a data transfer pipe between parent and child process,
	storing the child's pipe descriptor in 'cvar'.
	For send: 'buf' should point to 'len' bytes of data.
	If 'len' is 0, 'buf' is assumed to be null-terminated.
	For recv: 'buf' should have been created using 'ef_list_new(char, buf)'.

	ef_cmd_io_dup2(src, tgt, move): Duplicate a file descriptor in the child.
	This duplicates 'src' onto 'tgt', making the latter refer to the same object
	as specified by the former. If 'move' is true, also close 'src' afterwards.

ef_cmd_wait(async): Await commands dispatched on this async group.
If 'async' was given to ef_cmd_run as explained previously,
this function will wait for as many commands to finish
as have been started on this async group.
*/

#include <pthread.h>
#include <sys/wait.h>

typedef struct {
	char*  prog;
	char** args;
	int    status;
} EF_Cmd;

typedef struct {
	pid_t*     procs;
	pthread_t* threads;
} EF_Cmd_Async;

#define ef_cmd_async_new(name) \
	ef_auto_cmd_async_free EF_Cmd_Async ef_cmd_async_init(name)
#define ef_cmd_async_init(name) name = _ef_cmd_async_new()
EF_Cmd_Async _ef_cmd_async_new(void);

typedef enum {
	EF_CMD_IO_PIPE,
	EF_CMD_IO_DATA,
	EF_CMD_IO_DUP2,
} EF_Cmd_IO_Kind;

typedef struct {
	EF_Cmd_IO_Kind kind;

	union {
		struct {
			int parent;
			int child;
		} pipe;

		struct {
			pthread_t thread;
		} data;

		struct {
			int  src;
			int  tgt;
			bool move;
		} dup2;
	};
} EF_Cmd_IO;

typedef struct {
	bool          verbatim;
	EF_Cmd_Async* async;
	EF_Cmd_IO*    io;
} EF_Cmd_Run_Args;

#define ef_cmd_new(...) ef_auto_cmd_free EF_Cmd ef_cmd_init(__VA_ARGS__)

#define ef_cmd_init(name, _prog, ...)              \
	name = ef_loc(                                 \
		EF_Cmd cmd = {.prog = _prog};              \
		ef_list_init(cmd.args);                    \
		__VA_OPT__(ef_cmd_args(cmd, __VA_ARGS__)); \
		cmd;                                       \
	)

#define ef_cmd_args(cmd, ...) _ef_cmd_args(&(cmd), __VA_ARGS__, NULL)
void _ef_cmd_args(EF_Cmd* cmd, ...);

#define ef_cmd_io(...)              \
	.io = ef_expr(                  \
		ef_list_new(EF_Cmd_IO, io); \
		__VA_ARGS__;                \
		io;                         \
	)

#define ef_cmd_io_put(_kind, ...)      \
	(void) ef_list_put(                \
		io,                            \
		((EF_Cmd_IO) {                 \
			.kind = EF_CMD_IO_##_kind, \
			__VA_ARGS__                \
		})                             \
	)

#define ef_cmd_io_pipe(...) ef_cmd_io_pipe1( \
	ef_concat(_pfd, __LINE__),               \
	__VA_ARGS__                              \
)

#define ef_cmd_io_pipe1(fd, pnum, cnum, pvar, cvar)   \
	int fd[2] = {0};                                  \
	if(pipe(fd) < 0) ef_die("failed to create pipe"); \
	pvar = fd[pnum];                                  \
	cvar = fd[cnum];                                  \
	ef_cmd_io_put(                                    \
		PIPE,                                         \
		.pipe.parent = fd[pnum],                      \
		.pipe.child  = fd[cnum]                       \
	);

#define ef_cmd_io_pipe_recv(pvar, cvar) ef_cmd_io_pipe(0, 1, pvar, cvar)
#define ef_cmd_io_pipe_send(pvar, cvar) ef_cmd_io_pipe(1, 0, pvar, cvar)

typedef struct {
	union {
		struct {
			char*  buf;
			size_t len;
		} send;

		struct {
			char** buf;
		} recv;
	};

	int fd;
} EF_Cmd_IO_Data_Arg;

#define ef_cmd_io_data(...) ef_cmd_io_data1( \
	ef_concat(_dfd, __LINE__),               \
	ef_concat(_trd, __LINE__),               \
	ef_concat(_arg, __LINE__),               \
	__VA_ARGS__                              \
)

#define ef_cmd_io_data1(_dfd, _trd, _arg, dir, cvar, ...)            \
	int _dfd = -1;                                                   \
	ef_cmd_io_pipe_##dir(_dfd, cvar);                                \
	pthread_t          _trd = {0};                                   \
	EF_Cmd_IO_Data_Arg _arg = {.fd = _dfd, __VA_ARGS__};             \
	pthread_create(&_trd, NULL, ef_cmd_io_data_##dir##_func, &_arg); \
	ef_cmd_io_put(DATA, .data.thread = _trd)

#define ef_cmd_io_data_send(_buf, _len, cvar) \
	ef_cmd_io_data(send, cvar, .send.buf = _buf, .send.len = _len)
#define ef_cmd_io_data_recv(_buf, cvar) \
	ef_cmd_io_data(recv, cvar, .recv.buf = &(_buf))

#define ef_cmd_io_dup2(_src, _tgt, _move) ef_cmd_io_put( \
	DUP2,                                                \
	.dup2.src  = _src,                                   \
	.dup2.tgt  = _tgt,                                   \
	.dup2.move = _move,                                  \
)

void* ef_cmd_io_data_recv_func(void* _arg);
void* ef_cmd_io_data_send_func(void* _arg);

#define ef_cmd_run(cmd, ...) ef_loc(                      \
	_ef_cmd_run(&(cmd), (EF_Cmd_Run_Args) {__VA_ARGS__}); \
)
bool _ef_cmd_run(EF_Cmd* cmd, EF_Cmd_Run_Args args);

#define ef_cmd_wait(async) _ef_cmd_wait(&(async))
void _ef_cmd_wait(EF_Cmd_Async* async);

////////////////////////////////////////////////////////////////////////////////

#if __INCLUDE_LEVEL__ == 0 || defined(EF_IMPLEMENTATION) ///////////////////////

#include <linux/limits.h>
#include <printf.h>
#include <strings.h>
#include <sys/types.h>

static EF_LogLevel logLevel =
#ifdef NDEBUG
	EF_LL_INFO
#else
	EF_LL_NOTE
#endif
	;

static char* logTimeFmt;

static void printValidLogLevels(void);

#ifndef NDEBUG
bool ef_in_debugger = false;
#endif

static int ef_printf_bool(FILE* stream, const struct printf_info*, const void* const args[]) {
	bool b = *((bool*) args[0]);
	int  r = fputs(b ? "true" : "false", stream);
	return r == EOF ? -1 : (b ? 4 : 5);
}

static int ef_printf_bool_info(const struct printf_info*, size_t n, int argtypes[n], int size[n]) {
	if(n) {
		argtypes[0] = PA_INT;
		*size       = sizeof(bool);
	}

	return 1;
}

ef_init {
	_Static_assert(sizeof(f32) == 4, "we expect f32 to be 4 bytes");
	_Static_assert(sizeof(f64) == 8, "we expect f64 to be 8 bytes");

	////////////////////////////////////////

	register_printf_specifier('B', ef_printf_bool, ef_printf_bool_info);

	////////////////////////////////////////

	logTimeFmt = ef_env("EF_LOG_TS", "%F %T");

	const char* logLevelS = ef_env("EF_LOG");
	if(logLevelS != NULL) {
#define X(x, _)                               \
	else if(strcasecmp(logLevelS, #x) == 0) { \
		logLevel = EF_LL_##x;                 \
	}
		if(ef_streq(logLevelS, "-1") ||
		   ef_streq(logLevelS, "false") ||
		   ef_streq(logLevelS, "no")) {
			logLevel = EF_LL_Count;
		}
		EF_LOGLEVELS
		else {
			char*       end   = NULL;
			EF_LogLevel level = strtol(logLevelS, &end, 10);
			if(*end == 0 && level < EF_LL_Count) {
				logLevel = level;
			} else {
				ef_fail("invalid log level '%s'", logLevelS);
				printValidLogLevels();
				exit(1);
			}
		}
#undef X
	}

	////////////////////////////////////////

#ifndef NDEBUG
	const char* statusPath = "/proc/self/status";
	FILE*       statusFile = fopen(statusPath, "r");
	if(!statusFile) ef_die("failed to open %s", statusPath);

	ssize_t getline(char** restrict lineptr, size_t* restrict n, FILE* restrict stream);

	char*   line = NULL;
	size_t  cap  = 0;
	ssize_t len  = 0;
	while((len = getline(&line, &cap, statusFile)) != -1) {
		pid_t pid = 0;
		if(sscanf(line, "TracerPid: %d", &pid) > 0 && pid != 0) {
			char commPath[PATH_MAX] = {0};
			snprintf(commPath, sizeof(commPath), "/proc/%d/comm", pid);

			FILE* commFile = fopen(commPath, "r");
			if(!commFile) ef_die("failed to open parent comm file %s", commPath);

			if((len = getline(&line, &cap, commFile)) == -1)
				ef_die("failed to read from parent comm file %s", commPath);

			line[len - 1] = 0; // remove trailing newline

			for(char* str = ef_env("EF_BREAKPOINT_IGNORE", "strace");; str = NULL) {
				const char* ignore = strtok(str, ",");
				if(!ignore) break;
				if(ef_streq(line, ignore)) goto end;
			}

			ef_in_debugger = true;

		end:
			break;
		}
	}

	free(line);
	fclose(statusFile);
#endif
}

////////////////////////////////////////////////////////////////////////////////

void* ef_zalloc(size_t size) {
	void* ptr = malloc(size);
	if(ptr) memset(ptr, 0, size);
	return ptr;
}

bool ef_streq(const char* s1, const char* s2) {
	return strcmp(s1, s2) == 0;
}

bool ef_strpfx(const char* str, const char* pfx) {
	size_t plen = strlen(pfx);
	return strlen(str) >= plen && memcmp(str, pfx, plen) == 0;
}

////////////////////////////////////////////////////////////////////////////////

char* _ef_env(const char* name, char* val) {
	char* var = getenv(name);
	return (!var || strlen(var) == 0) ? val : var;
}

////////////////////////////////////////////////////////////////////////////////

#include <stdarg.h>
#include <time.h>

__thread EF_Loc ef_tmp_loc;

void ef_tmp_loc_reset(bool* ok) {
	if(*ok) ef_tmp_loc = (EF_Loc) {0};
}

void _ef_log(EF_LogLevel level, EF_Loc loc, const char* fmt, ...) {
	if(level < logLevel) return;

	char   buf[256] = {0};
	time_t now      = time(NULL);
	strftime(buf, sizeof(buf), logTimeFmt, localtime(&now));

	const char* levelStr = NULL;
	switch(level) {
#define X(x, c)                        \
	case EF_LL_##x:                    \
		levelStr = "\x1B[" #c "m[" #x; \
		break;
		EF_LOGLEVELS
#undef X
	default:
	}

	if(ef_tmp_loc.file) loc = ef_tmp_loc;

	fprintf(
		stderr,
		"%s] [%s] %s:%zu: %s: ",
		levelStr, buf, loc.file, loc.line, loc.func
	);

	va_list va;
	va_start(va, fmt);
	vfprintf(stderr, fmt, va);
	va_end(va);

	fprintf(stderr, "\x1B[m\n");
}

static void printValidLogLevels(void) {
	fprintf(stderr, "Valid log levels are:\n");
#define X(x, c) fprintf(stderr, "  \x1B[%dm%s\x1B[m (%d)\n", c, #x, EF_LL_##x);
	EF_LOGLEVELS
#undef X
	fprintf(stderr, "Or specify -1, 'false' or 'no' to disable logging\n");
}

////////////////////////////////////////////////////////////////////////////////

#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef NDEBUG
void ef_backtrace(void) {
	if(prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY) < 0)
		ef_die("failed to set PTRACER_ANY");

	char pid_buf[32] = {0};
	snprintf(pid_buf, sizeof(pid_buf), "--pid=%d", getpid());

	pid_t pid = fork();
	switch(pid) {
	case -1:
		ef_die("failed to fork");

	case 0:
		const char* efbt =
			"python\n"
			"frame = gdb.newest_frame()\n"
			"count = 0\n"
			"while frame is not None:\n"
			"  count += 1\n"
			"  frame = frame.older()\n"
			"gdb.execute(f'bt full -{count - 2}')\n";

		execlp(
			"gdb", "gdb",
			"--batch", "--nx",
			"-ex=set style enabled",
			"-ex", efbt,
			pid_buf,
			NULL
		);

		ef_die("failed to run gdb");

	default:
		waitpid(pid, NULL, 0);
	}

	// best-effort
	prctl(PR_SET_PTRACER, 0);
}
#endif

////////////////////////////////////////////////////////////////////////////////

#include <unistd.h>

void _ef_free(void* _val) {
	void** val = _val;
	void*  ptr = *val;
	if(ptr == NULL) return;

	free(ptr);

	*val = 0;
}

void _ef_str_free(char** val) {
	char* ptr = *val;
	if(ptr == NULL) return;

	extern char end; // end of process image
	char*       stk = __builtin_frame_address(0);
	if(ptr > &end && ptr < stk) free(ptr);

	*val = 0;
}

void _ef_list_free(void* _val) {
	void** val = _val;
	void*  ptr = *val;
	if(ptr == NULL) return;

	free(ef_list_hdr(ptr));

	*val = NULL;
}

void _ef_map_free(void* _val) {
	EF_Map** val = _val;
	EF_Map*  ptr = *val;
	if(ptr == NULL) return;

	ef_list_for(ptr->ptr) {
		ef_list_free(ptr->ptr[i]);
	}

	ef_list_free(ptr->ptr);
	free(ptr);

	*val = 0;
}

void _ef_cmd_free(void* val) {
	EF_Cmd* cmd = val;
	if(cmd == NULL) return;

	ef_str_free(cmd->prog);
	ef_list_for(cmd->args) {
		ef_str_free(cmd->args[i]);
	}
	ef_list_free(cmd->args);

	memset(cmd, 0, sizeof(*cmd));
}

void _ef_cmd_async_free(void* val) {
	EF_Cmd_Async* async = val;
	if(async == NULL) return;

	ef_list_free(async->procs);
	ef_list_free(async->threads);

	memset(async, 0, sizeof(*async));
}

void _ef_close(int* val) {
	close(*val);
	*val = -1;
}

void _ef_fclose(FILE** val) {
	if(*val == NULL) return;
	fclose(*val);
	*val = NULL;
}

////////////////////////////////////////////////////////////////////////////////

#if __clang__
void ef_call_defer(void (^*blk)(void)) {
	(*blk)();
}
#endif

////////////////////////////////////////////////////////////////////////////////

#include <sys/param.h>

static u8 ef_list_buf[1 << 30];

void _ef_list_bounds(size_t i, size_t len) {
	if(i >= len) ef_diex("index out of range: %zu >= %zu", i, len);
}

EF_List_Hdr* ef_list_hdr(void* ptr) {
	static EF_List_Hdr zero = {0};
	if(!ptr) return &zero;
	return &((EF_List_Hdr*) (ptr))[-1];
}

#ifdef EF_LIST_STATS
size_t ef_list_reallocs(void* ptr) {
	return ef_list_hdr(ptr)->reallocs;
}
#endif

void* _ef_list_new(size_t ets, size_t cap, bool zero) {
	size_t off  = sizeof(EF_List_Hdr);
	size_t size = off + ets * cap;

	void* base = zero ? ef_zalloc(size) : malloc(size);
	if(!base) ef_die("allocation of cap %zu (%zu bytes)failed", cap, size);

	*((EF_List_Hdr*) base) = (EF_List_Hdr) {
		.ets = ets,
		.cap = cap,
	};

	return (u8*) base + off;
}

void _ef_list_grow(void** ptr, bool zero) {
	EF_List_Hdr* hdr = ef_list_hdr(*ptr);
	if(hdr->len <= hdr->cap) return;

#ifdef EF_LIST_STATS
	hdr->reallocs++;
#endif

	size_t ets = hdr->ets;

	size_t oldCap = hdr->cap;
	while(hdr->cap < hdr->len)
		hdr->cap <<= 1;
	size_t newCap = hdr->cap;

	size_t off  = sizeof(*hdr);
	size_t size = off + ets * hdr->cap;

	u8* base = realloc(hdr, size);
	if(!base) ef_die("reallocation to cap %zu (%zu bytes) failed", newCap, size);

	if(zero) memset(
		base + off + ets * oldCap,
		0, ets * (newCap - oldCap)
	);

	*ptr = base + off;
}

size_t _ef_list_get(void* ptr, size_t i) {
	_ef_list_bounds(i, ef_list_len(ptr));
	return i;
}

void* _ef_list_put(void** ptr, size_t n) {
	size_t ets = ef_list_ets(*ptr);
	size_t len = ef_list_len(*ptr);

	ef_list_len(*ptr) += n;
	_ef_list_grow(ptr, false);

	return (u8*) *ptr + ets * len;
}

void* _ef_list_pop(void* ptr) {
	size_t ets = ef_list_ets(ptr);
	size_t len = ef_list_len(ptr)--;
	_ef_list_bounds(0, len);

	return (u8*) ptr + ets * (len - 1);
}

void* _ef_list_ins(void** ptr, size_t n, size_t i) {
	size_t ets = ef_list_ets(*ptr);
	size_t len = ef_list_len(*ptr);
	_ef_list_bounds(i, len + 1);

	ef_list_len(*ptr) += n;
	_ef_list_grow(ptr, false);

	u8* src = (u8*) (*ptr) + ets * i;
	u8* dst = src + ets * n;
	memmove(dst, src, ets * (len - i));
	return src;
}

void* _ef_list_del(void* ptr, size_t i) {
	size_t ets = ef_list_ets(ptr);
	size_t len = ef_list_len(ptr)--;
	_ef_list_bounds(i, len);

	memcpy(ef_list_buf, (u8*) ptr + ets * i, ets);

	u8* dst = (u8*) ptr + ets * i;
	u8* src = dst + ets;
	memmove(dst, src, ets * (len - i - 1));

	return ef_list_buf;
}

void* _ef_list_swp(void* ptr, size_t i) {
	size_t ets = ef_list_ets(ptr);
	size_t len = ef_list_len(ptr)--;
	_ef_list_bounds(i, len);

	u8* src = (u8*) ptr + ets * (len - 1);
	u8* dst = (u8*) ptr + ets * i;
	memcpy(ef_list_buf, dst, ets);
	memcpy(dst, src, ets);

	return ef_list_buf;
}

////////////////////////////////////////////////////////////////////////////////

u64 ef_fnv1a(const void* data, size_t len) {
	u64 hash = 0xcbf29ce484222325;

	for(size_t i = 0; i < len; i++) {
		hash ^= ((u8*) data)[i];
		hash *= 0x100000001b3;
	}

	return hash;
}

void** _ef_map_ptr(EF_Map* map) {
	return map->ptr;
}

#ifdef EF_MAP_STATS
size_t _ef_map_collisions(EF_Map* map) {
	return map->collisions;
}

size_t _ef_map_load(EF_Map* map) {
	return map->load;
}

double _ef_map_load_factor(EF_Map* map) {
	return (double) map->load / ef_list_len(map->ptr);
}

size_t _ef_map_max_slot_len(EF_Map* map) {
	return map->max_slot_len;
}
#endif

EF_Map* _ef_map_new(size_t ets, EF_Key (*key)(void*), size_t slots) {
	EF_Map* map = calloc(1, sizeof(*map));
	if(!map) ef_die("failed to allocate map");

	map->ets = ets;
	map->key = key;
	map->ptr = _ef_list_new(ets, slots, true);

	ef_list_len(map->ptr) = slots;

	return map;
}

void* _ef_map_get(EF_Map* map, void* needle) {
	EF_Key want = map->key(needle);
	u64    hash = ef_fnv1a(want.ptr, want.len) % ef_list_len(map->ptr);

	void* slot = map->ptr[hash];
	if(!slot) slot = _ef_list_new(map->ets, EF_LIST_INIT, true);

	void* result = NULL;

	ef_list_for(slot) {
		void*  item = (u8*) slot + map->ets * i;
		EF_Key have = map->key(item);

		if(have.len == want.len &&
		   memcmp(have.ptr, want.ptr, have.len) == 0) {
			result = item;
			break;
		}
	}

	if(!result) {
#ifdef EF_MAP_STATS
		size_t len = ef_list_len(slot);
		if(len > 0) map->collisions++;
		map->load++;
		map->max_slot_len = MAX(map->max_slot_len, len + 1);
#endif

		result = _ef_list_put(&slot, 1);
		memset(result, 0, map->ets);
	}

	map->ptr[hash] = slot;
	return result;
}

////////////////////////////////////////////////////////////////////////////////

#include <libgen.h>

void ef_flag_exec_Bool(EF_Flag* flag, char* arg, char**) {
	if(ef_strpfx(arg, "--no-")) {
		*flag->Bool.ptr = false;
	} else {
		*flag->Bool.ptr = true;
	}
}

typedef long (*Conv)(char* str, char** end, int base);

static long ef_flag_exec_conv(char* arg, char** args, Conv conv) {
	char* str = args[0];
	char* end = NULL;

	int base = 10;
	if(ef_strpfx(str, "0b")) {
		base = 2;
	} else if(ef_strpfx(str, "0o")) {
		base = 8;
		str += 2; // strtol does not support the 0o prefix
	} else if(ef_strpfx(str, "0x")) {
		base = 16;
	}

	long result = conv(str, &end, base);
	if(*str == 0 || *end != 0) ef_diex(
		"flag %s: failed to parse '%s' as integer",
		arg, str
	);
	return result;
}

void ef_flag_exec_Int(EF_Flag* flag, char* arg, char** args) {
	*flag->Int.ptr = ef_flag_exec_conv(arg, args, __extension__(Conv) strtol);
}

void ef_flag_exec_UInt(EF_Flag* flag, char* arg, char** args) {
	if(ef_strpfx(args[0], "-")) ef_diex(
		"flag %s: expected unsigned value, but got '%s'",
		arg, args[0]
	);

	*flag->UInt.ptr = ef_flag_exec_conv(arg, args, __extension__(Conv) strtoul);
}

void ef_flag_exec_Float(EF_Flag* flag, char* arg, char** args) {
	char* str = args[0];
	char* end = NULL;

	*flag->Float.ptr = strtod(str, &end);
	if(*str == 0 || *end != 0) ef_diex(
		"flag %s: failed to parse '%s' as float",
		arg, str
	);
}

void ef_flag_exec_String(EF_Flag* flag, char*, char** args) {
	*flag->String.ptr = args[0];
}

void ef_flag_exec_Action(EF_Flag* flag, char*, char**) {
	*flag->Action.ptr = true;
}

void ef_flag_exec_Command(EF_Flag* flag, char*, char** args) {
	flag->Command.ptr->run = true;

	EF_Flag* flags = flag->Command.ptr->flags;

	*(EF_Flag**) _ef_list_put((void*) &ef_flag_stack, 1) = flags;
	_ef_flag_parse(flags, (int*) &flag->args, &args);
	_ef_list_pop(ef_flag_stack);
}

EF_Flag** ef_flag_stack;

static void ef_flags_free(EF_Flag* flags) {
	ef_list_for(flags) {
		EF_Flag flag = flags[i];

		char** lflgs = flag.lflgs;
		ef_list_for(lflgs) {
			free(lflgs[i]);
		}
		ef_list_free(lflgs);

		if(flag.kind == EF_Flag_Kind_Command) {
			ef_flags_free(flag.Command.def.flags);
		}
	}
	ef_list_free(flags);
}

ef_init {
	ef_list_init(ef_flag_stack);
	ef_list_init(*ef_list_put(ef_flag_stack, 0));
}

ef_fini {
	ef_flags_free(ef_flag_stack[0]);
	ef_list_free(ef_flag_stack);
}

char*  ef_flag_rest_name;
char** ef_flag_rest_list;

ef_fini {
	ef_list_free(ef_flag_rest_list);
}

int    ef_argc;
char** ef_argv;

void ef_flag_init_command(EF_Flag_Command* cmd) {
	EF_Flag** flags = _ef_list_put((void*) &ef_flag_stack, 1);
	*flags          = _ef_list_new(sizeof(**flags), EF_LIST_INIT, false);
	cmd->flags      = *flags;
}

EF_Flag _ef_flag_init(EF_Flag_Kind kind, char* desc, char sflg, ...) {
	int asprintf(char** restrict strp, const char* restrict fmt, ...);

	EF_Flag flag = {
		.kind  = kind,
		.desc  = desc,
		.sflg  = sflg,
		.lflgs = _ef_list_new(sizeof(*flag.lflgs), EF_LIST_INIT, false),
	};

	bool hasName = sflg != 0;

	va_list va;
	va_start(va);

	for(;;) {
		char* lflg = va_arg(va, char*);
		if(!lflg) break;
		if(strlen(lflg) == 0) ef_diex("long flag name is empty");

		if(asprintf(
			   _ef_list_put((void*) &flag.lflgs, 1),
			   "%s%s",
			   kind == EF_Flag_Kind_Command ? "" : "--",
			   lflg
		   ) < 0)
			ef_die("failed to alloc long flag name");

		hasName = true;
	}

	if(!hasName) ef_diex("no flag names defined");

	switch(kind) {
#define X(_kind, type, _args, _)          \
	case EF_Flag_Kind_##_kind:            \
		flag.args = _args;                \
		flag.exec = ef_flag_exec_##_kind; \
		break;
		EF_FLAG_KINDS_NORMAL
#undef X

#define X(kind, type, _args, _)          \
	case EF_Flag_Kind_##kind:            \
		flag.args = _args;               \
		flag.exec = ef_flag_exec_##kind; \
		break;
		EF_FLAG_KINDS_SPECIAL
#undef X
	}

	return flag;
}

static bool ef_flag_matches(EF_Flag flag, char* arg) {
	if(flag.sflg != 0 && strlen(arg) == 2 && arg[1] == flag.sflg) return true;

	static char buf[1 << 10];

	ef_list_for(flag.lflgs) {
		char* lflg = flag.lflgs[i];
		if(ef_streq(arg, lflg)) return true;

		if(flag.kind == EF_Flag_Kind_Bool) {
			snprintf(buf, sizeof(buf), "--no-%s", &lflg[2]);
			if(ef_streq(arg, buf)) return true;
		}
	}

	return false;
}

void _ef_flag_parse(EF_Flag* flags, int* argc, char*** argv) {
	ef_flag_init(ef_expr, Action, bool, help, false, "Show help", 0, "help");

	bool version = false;
	if(ef_list_len(ef_flag_stack) == 1) {
		ef_flag_init(ef_expr, Action, bool, x, false, "Show version", 0, "version");
		ef_flag_last.Action.ptr = &version;
	}

	EF_Loc loc = ef_tmp_loc;

	ef_list_for(flags) {
		EF_Flag flag = flags[i];
		switch(flag.kind) {
#define X(kind, type, args, _)          \
	case EF_Flag_Kind_##kind:           \
		*flag.kind.ptr = flag.kind.def; \
		break;
			EF_FLAG_KINDS_ALL
#undef X
		}
	}

	while((*argc)-- > 0) {
		char* arg = ((*argv)++)[0];
		if(ef_streq(arg, "--")) {
			if(ef_flag_rest_list != NULL)
				ef_list_put_many(ef_flag_rest_list, *argv, *argc);

			break;
		}

		bool matched = false;
		ef_list_for(flags) {
			EF_Flag flag = flags[i];
			ef_tmp_loc   = flag.loc;

			if(ef_flag_matches(flag, arg)) {
				if((size_t) argc < flag.args)
					ef_diex(
						"flag %s: needs %zu argument%s, but only got %d",
						arg, flag.args, flag.args > 1 ? "s" : "", *argc
					);

				if(flag.kind == EF_Flag_Kind_Command) {
					flag.args = *argc;
				}

				flag.exec(&flag, arg, *argv);

				if(flag.kind == EF_Flag_Kind_Command) {
					*argv += *argc - flag.args;
					*argc = flag.args;
					return;
				}

				*argc -= flag.args;
				*argv += flag.args;
				matched = true;
				break;
			}
		}

		ef_tmp_loc = loc;

		if(!matched) {
			if(arg[0] != '-' && ef_flag_rest_list != NULL) {
				ef_list_put(ef_flag_rest_list, arg);
			} else {
				ef_diex("unknown argument '%s'", arg);
			}
		}
	}

	if(help) ef_flag_help(flags);
	if(version) ef_flag_version();
}

static char* ef_flag_argstr(EF_Flag flag, size_t pad) {
	static char buf[1 << 10];
	memset(buf, 0, sizeof(buf));

	switch(flag.kind) {
#define X(_kind, _type, _args, fmt)    \
	case EF_Flag_Kind_##_kind:         \
		snprintf(                      \
			buf, sizeof(buf),          \
			"(%-*sdefault: %" fmt ")", \
			(int) pad + 2,             \
			#_kind ", ",               \
			flag._kind.def             \
		);                             \
		break;
		EF_FLAG_KINDS_NORMAL
#undef X
	default:
	}

	return buf;
}

void ef_flag_help(EF_Flag* flags) {
	bool anyCommand   = false;
	bool anyOption    = false;
	bool anyShortFlag = false;

	size_t maxCommand = 0;
	size_t maxOption  = 0;
	size_t maxKind    = 0;
	size_t maxArgstr  = 0;
#define MAXW(x) x = MAX(x, width);

	ef_list_for(flags) {
		EF_Flag flag = flags[i];
#define X(_kind, _0, _1, _2) || flag.kind == EF_Flag_Kind_##_kind
		if(0 EF_FLAG_KINDS_SPECIAL) continue;
#undef X

		size_t width = 0;
		switch(flag.kind) {
#define X(_kind, _0, _1, _2)    \
	case EF_Flag_Kind_##_kind:  \
		width = strlen(#_kind); \
		break;
			EF_FLAG_KINDS_NORMAL
#undef X
		default:
		}

		MAXW(maxKind);
	}

	ef_list_for(flags) {
		EF_Flag flag = flags[i];
		if(flag.kind == EF_Flag_Kind_Command) {
			anyCommand = true;

			size_t width = 2 + strlen(flag.lflgs[0]);
			MAXW(maxCommand);
		} else {
			anyOption = true;
			if(flag.sflg)
				anyShortFlag = true;

			size_t width = 2 * ef_list_len(flag.lflgs) + 4;

			ef_list_for(flag.lflgs) {
				width += strlen(flag.lflgs[i]);
				if(flag.kind == EF_Flag_Kind_Bool) width += 4;
			}

			MAXW(maxOption);

			width = 1 + strlen(ef_flag_argstr(flag, maxKind));
			MAXW(maxArgstr);
		}
	}

	if(!anyShortFlag) maxOption -= 4;

	printf("[1mUsage[m");
	for(int i = 0; i < ef_argc - 1; i++)
		printf(" %s", ef_argv[i]);

	printf(
		"%s%s",
		anyCommand ? " [COMMAND]" : "",
		anyOption ? " [OPTION]..." : ""
	);

	if(ef_flag_rest_name) {
		printf(" [%s]...", ef_flag_rest_name);
	}

	puts("");

	if(anyCommand) {
		printf("\n[1mCommands:[m\n");
		ef_list_for(flags) {
			EF_Flag flag = flags[i];
			if(flag.kind != EF_Flag_Kind_Command) continue;

			size_t width = 0;

			width += printf("  [1m%s[m", flag.lflgs[0]) - 7;
			printf("%*s", (int) (maxCommand - width), "");
			printf("    %s\n", flag.desc);
		}
	}

	if(anyOption) {
		printf("\n[1mOptions:[m\n");
		ef_list_for(flags) {
			EF_Flag flag = flags[i];
			if(flag.kind == EF_Flag_Kind_Command) continue;

			bool   comma = false;
			size_t width = 0;

			width += printf("  [1m") - 4;
			if(flag.sflg) {
				width += printf("-%c", flag.sflg);
				comma = true;
			} else if(anyShortFlag) {
				width += printf("    ");
			}

			ef_list_for(flag.lflgs) {
				if(comma) width += printf(", ");

				if(flag.kind == EF_Flag_Kind_Bool) {
					width += printf("--(no-)%s", &flag.lflgs[i][2]);
				} else {
					width += printf("%s", flag.lflgs[i]);
				}

				comma = true;
			}

			printf("%*s", (int) (maxOption - width), "");

			width = printf("[m %s", ef_flag_argstr(flag, maxKind)) - 3;
			printf("%*s", (int) (maxArgstr - width), "");

			printf("    %s\n", flag.desc);
		}
	}

	exit(0);
}

void ef_flag_version(void) {
	printf(
		"%s version %s\n",
		basename(ef_argv[0]),
		VERSION
	);

	exit(0);
}

////////////////////////////////////////////////////////////////////////////////

#include <fcntl.h>

EF_Cmd_Async _ef_cmd_async_new(void) {
	EF_Cmd_Async result = {0};
	ef_list_init(result.procs);
	ef_list_init(result.threads);
	return result;
}

void _ef_cmd_args(EF_Cmd* cmd, ...) {
	va_list va;
	va_start(va);

	for(;;) {
		char* arg = va_arg(va, char*);
		if(arg == NULL) break;
		ef_list_put(cmd->args, arg);
	}

	va_end(va);
}

void* ef_cmd_io_data_recv_func(void* _arg) {
	int f_setpipe_sz = 0x407;
	int f_getpipe_sz = 0x408;

	EF_Cmd_IO_Data_Arg arg = *(EF_Cmd_IO_Data_Arg*) _arg;

	// best-effort
	fcntl(arg.fd, f_setpipe_sz, 1 << 20);

	size_t pipe_cap = fcntl(arg.fd, f_getpipe_sz);
	if(pipe_cap < 0) ef_die("failed to get pipe capacity");
	char buf[pipe_cap];

	for(;;) {
		ssize_t n = read(arg.fd, buf, sizeof(buf));
		if(n < 0) ef_die("failed to read data");
		if(n == 0) break;
		ef_list_put_many(*arg.recv.buf, buf, n);
	}

	close(arg.fd);
	return NULL;
}

void* ef_cmd_io_data_send_func(void* _arg) {
	EF_Cmd_IO_Data_Arg arg = *(EF_Cmd_IO_Data_Arg*) _arg;
	if(arg.send.len == 0) arg.send.len = strlen(arg.send.buf);

	for(size_t len = 0; len < arg.send.len;) {
		ssize_t n = write(arg.fd, &arg.send.buf[len], arg.send.len - len);
		if(n < 0) ef_die("failed to write data");
		if(n == 0) break;
		len += n;
	}

	close(arg.fd);
	return NULL;
}

bool _ef_cmd_run(EF_Cmd* cmd, EF_Cmd_Run_Args args) {
	int pipe2(int pipefd[2], int flags);
	int o_cloexec = 0x80000;

	if(!args.verbatim) ef_list_ins(cmd->args, 0, cmd->prog);
	ef_list_put(cmd->args, NULL);

	bool await = args.async == NULL;
	if(await) {
		EF_Cmd_Async async = _ef_cmd_async_new();
		args.async         = &async;
	}

	int fd[2] = {0};
	if(pipe2(fd, o_cloexec) < 0) ef_die("failed to create pipe");

	pid_t pid = fork();
	if(pid < 0) ef_die("failed to fork");
	if(pid == 0) {
		ef_list_for(args.io) {
			EF_Cmd_IO io = args.io[i];
			switch(io.kind) {
			case EF_CMD_IO_PIPE:
				close(io.pipe.parent);
				break;

			case EF_CMD_IO_DATA:
				break;

			case EF_CMD_IO_DUP2:
				if(dup2(io.dup2.src, io.dup2.tgt) < 0)
					ef_die(
						"failed to dup2 %d -> %d",
						io.dup2.src,
						io.dup2.tgt
					);
				if(io.dup2.move) close(io.dup2.src);
				break;
			}
		}

		close(fd[0]);
		execvp(cmd->prog, cmd->args);
		write(fd[1], "", 1);
		exit(255);
	}

	ef_list_for(args.io) {
		EF_Cmd_IO io = args.io[i];
		switch(io.kind) {
		case EF_CMD_IO_PIPE:
			close(io.pipe.child);
			break;

		case EF_CMD_IO_DATA:
			ef_list_put(args.async->threads, io.data.thread);
			break;

		case EF_CMD_IO_DUP2:
			break;
		}
	}
	ef_list_free(args.io);

	close(fd[1]);
	char buf;
	int  n = read(fd[0], &buf, sizeof(buf));
	if(n < 0) ef_die("failed to read from process %d's pipe", pid);
	close(fd[0]);

	ef_list_put(args.async->procs, pid);

	if(await) {
		_ef_cmd_wait(args.async);
		_ef_cmd_async_free(args.async);
	}

	return n == 0;
}

void _ef_cmd_wait(EF_Cmd_Async* async) {
	ef_list_for(async->procs)
		waitpid(async->procs[i], NULL, 0);

	ef_list_for(async->threads)
		pthread_join(async->threads[i], NULL);

	ef_list_len(async->procs)   = 0;
	ef_list_len(async->threads) = 0;
}

////////////////////////////////////////////////////////////////////////////////

#endif // __INCLUDE_LEVEL__/EF_IMPLEMENTATION guard

/**
This is free and unencumbered software released into the public domain.

Anyone is free to copy, modify, publish, use, compile, sell, or
distribute this software, either in source code form or as a compiled
binary, for any purpose, commercial or non-commercial, and by any
means.

In jurisdictions that recognize copyright laws, the author or authors
of this software dedicate any and all copyright interest in the
software to the public domain. We make this dedication for the benefit
of the public at large and to the detriment of our heirs and
successors. We intend this dedication to be an overt act of
relinquishment in perpetuity of all present and future rights to this
software under copyright law.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.

For more information, please refer to <https://unlicense.org>
*/
