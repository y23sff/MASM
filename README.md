# MASM v0.1.19
masm is a modular assembler the main problem with
other assemblers is when you are writing a 
useful piece of code in assembly you only care about
one specific computer architecture and at 2026
all of the compilers switched into LLVM backend
which perspective of mine is a very useful but bloated
software

# MODULARITY
masm has modules and these modules all of them depend
on core.h this file handles the typedefinitions
and structares all of the context handled by Context
pointer which would be passed trough the functions

# SUPPORTS
with masm v0.1.19 PreRelease handles:

* x86-64, x86 (full support)

* arm64, arm (half support)

* rv64gc, rv32gc (full support)

* wasm64, wasm32 (half support)

with these formats:

* elf64, elf32 (full support)

* coff (full support)

* macho (half support)

* bin (full support)

* wasm64, wasm32 (half support)

* android executable (!experimental)

# HOW TO LEARN MASM
well as a developer i hate to write or teach someone
so ill only be creating examples which in examples
folder and you can learn from the ISA.txt which
contains all of the COMMON ISA instructions

# WHATS X26A
before i was developing this project my mind set was
very diffirent so i created x26 which means 2026
standart but it was very bad so i created another
one which i like the most x26a you can use

* #include
* #export
* #extern
* #ifndef
* #ifdef
* #define
* #endif
* string
* .section
* resb(resq resd not supported maybe in x27?)

NOTE: there is special definitions which is for
target arch or format like ARCH_<ARCH_NAME>
for example: 
```
#ifdef ARCH_X86
string arch_special_context "old chunky boy"
#endif
```

# HOW TO CONTRIBUTE
just create a new pull request but you should strictly: 

* no full rewrite in another languange

* no bloat and no dependincies should be used in contribution

* if you created a new module please write examples for that

# AI USAGE
do not use ai in this project expect some lazy job such as creating table for the encoder do not cross the line

# LICENSE
this project is under the GPLv3 license

