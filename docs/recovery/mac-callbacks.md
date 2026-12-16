# Macintosh callback contracts

The optional [checker](../../tools/otmatch/check_mac_callbacks.py) exercises the three Macintosh callback entries on synthetic records with Unicorn's M68000 core. It links seven independently compiled C modules from the pinned game object. The emulator contributes **zero matching bytes**. The [assembler and linker](#building-the-entries) verify the 78 bytes separately. It neither installs tasks on the host nor contacts a network.

After building the Macintosh C object, run from the repository root with `$run` set to the directory containing `resource-map.json`. Pass `--fork` for a different location of the original Macintosh resource fork.

```powershell
$obj = (Get-Item "$run/mpw-*/helpers.o").FullName
python -B tools/otmatch/check_mac_callbacks.py --object $obj --self-test
```

By default only the three wrapper bodies come from the original program. The checker validates the complete fork, individual wrapper hashes and jump table, then separately relocates and compares the relevant C callers and workers. It executes only the task installation portions of ModelInit and PktInit, the saved-A5 setup in OpenMaster, ListenForConfig and the three workers. All offsets are hexadecimal.

| Wrapper | CODE and offset | Slot | Worker | Saved state |
| --- | --- | --- | --- | --- |
| ConfigCompletion | 1 +154c | 0152 | ProcessConfigRequest via slot 08ba | D3–D7 and A2–A6 |
| PacketRetrace | 1 +1fd8 | 019a | DispatchMessages at 1 +2224 | D2–D7 and A2–A6, linked frame |
| ModelRetrace | 17 +0004 | 0be2 | AdvanceClock at 17 +23fa | D2–D7 and A2–A6, linked frame |

Every wrapper takes the task or request pointer in A0. The application's A5 is the long immediately before that record. At callback time the test supplies a different current process and checks the worker's actual C argument, A5, return address and saved stack contents. Each case runs once normally and once with the saved set disturbed after the worker returns. The wrapper must restore every saved value and remove the C argument.

Ten cases passed. The retrace setup stops at VInstall after checking its task pointer. Model retrace resets the countdown to 75 and leaves the idle day counter unchanged. Packet retrace resets it to 10. A pending packet with no handler is cleared only when delivery is active. For Config, a synthetic request with command zero is copied in full and the listener is rearmed. A simulated TickCount of 1000 exercises both sides of the 300-tick expiry test. The checker verifies the asynchronous PGetRequest arguments and supplies a successful return without performing I/O. These tests do not exercise real interrupts, active model progression, packet receivers or other configuration commands.

The twelve negative controls cover changed wrapper, setup and worker bytes, the object pin and an incompatible callback object. An optional `--callbacks-object` accepts three independently built MPW modules named ConfigCompletion, PACKETRETRACE and MODELRETRACE in their original segments. Each must have one symbolic reference to its C worker. The checker relocates each module, requires exact equality to the corresponding wrapper and then runs those modules through the same tests. A standalone run without that option tests the disc entries. The build supplies the object when available.

### Evidence for the entry convention

The November 1993 prerelease interfaces on E.T.O. 13 explain the
68000 entry convention in `Retrace.h` lines 29–43 and `AppleTalk.h`
lines 539–557. Both pass a pointer in A0. Under the default 68K
settings in `ConditionalMacros.h` lines 41–54, `NewVBLProc` and
`NewATPCompletionProc` cast the procedure pointer. They emit no code
to place the pointer on the C stack or to set up A5.

The 68K branch in MacApp 3.1b1's `UBusyCursor.cp` lines 262–284
fetches the task pointer before switching A5. It stores the application
A5 immediately before the task, as the two retrace wrappers do.
*Inside Macintosh, Processes*, chapter 4, listings 4-9 and 4-10,
likewise separates the entry point from the worker and keeps both in
one segment. That example puts A5 after the task. These sources help
explain the layout and the extra entry code. They leave the game's
assembler and exact options unknown.

## Building the entries

[callbacks.a](../../src/otmac/callbacks.a) contains only the three
system entries. The request handler takes 22 bytes, and each timer
takes 28. All three call named C workers. The assembler emits a
relocation for each call. The linker resolves two inside their own
segments and one through the loader slot for ProcessConfigRequest.
The three bodies add 78 verified bytes and finish Model (CODE 17).

Place both forks of Asm from the MPW 3.2.3 tools directory in
`MPW_KIT`. The guest uses the unmodified mps runner and ToolServer
already in the kit. Preserve each fork as raw binary data.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| Asm.data | 10,240 | `fa84125c5756db02c0007e297e3dd6db1433a5b950e648bae73bbab84d53e3d9` |
| Asm.rsrc | 198,655 | `e19ce58ab948c9fde283100c4a5381a3a0663b1725862067842b26423ac5a193` |

The build uses Asm 3.2.2 with `-case obj -model near -sym off`.
The [object reader](../../tools/otmatch/mac_callback_entries.py)
checks the entire 294-byte object, module order, segments, sizes and
three worker references. It rejects extra data, labels, gaps or
unexpected offsets. Removing both assembler forks leaves the C-only
build available. A partial kit or changed input fails the build.

The assembled object is `entries/callbacks.o`. The separate experimental
C build writes `callbacks/callbacks.o`. They cannot be interchanged.
For a build with Asm, rerun the emulator tests from the repository root
with the object paths from that build.

```powershell
python -B tools/otmatch/check_mac_callbacks.py --object $obj `
    --callbacks-object "$run/entries/callbacks.o" --self-test
```

## Why assembly

The [C compiler comparison](mac-build.md#compiler-evidence) identifies
MPW C 3.2.4, near code, 68000 instructions and the normal optimizer
as a reproducible configuration. The timer installers and their C
workers match. The system enters the wrappers with the pointer in A0,
while an ordinary C function reads the argument from the stack. A
parameter pragma on an inline declaration changes the caller and
cannot implement this entry sequence.

The compiler's INITPROC and FINISHPROC routines call SAVEREGS through
slot 0982. In the pinned C resource fork, SAVEREGS considers D0–D7
and A0–A5, then shifts in two zeros for A6 and A7 at file offsets
478bc–478c8. Testing all 65,536 register-use patterns produced no
save mask containing A6. Every CD callback includes A6 in the saved
list. None of the 450 entry saves in the 696-function C object saves
A5, A6 or A7. Changing which registers a C worker uses cannot produce
the required entry.

To repeat the [compiler check](../../tools/otmatch/check_mac_entry_masks.py),
use the kit and the same helpers object as the callback tests. The checker
runs the compiler's register-mask calculation under Unicorn and skips
only the optional diagnostic call. It also checks the three Main unpackers,
which save all sixteen registers. This establishes a limitation in the
compiler entry sequence. It does not identify the language of the loop bodies.

```powershell
python -B tools/otmatch/check_mac_entry_masks.py --kit a/mpw-kit --object $obj
```

The handwritten entries use `ADDQ.W #4,SP` to discard the pointer.
Both word and long forms update the entire address register, but the
long form changes one byte in each routine. Asm 3.2, 3.2.2 and 3.3.1
all emitted identical release objects for these sources. This result
does not establish the original assembler or original spelling.

## C callback comparison

The [experimental C wrappers](../../src/otmac/experimental/callbacks.c)
call Apple's GetA0 before any other function. Each loads A5 from the
longword immediately before the supplied record, calls the linked game
worker, then restores the interrupted process with SetA5. The emulator
places a separate copy of Apple's four-byte GetA0 in each test segment
for a local call. An A5-relative call would depend on the very global
base the wrapper is trying to obtain.

For a kit build with `MAC_CHECK_68K=1`, put the original data fork
`LAPAsmUtil.a.o` in `MPW_LIBS`. It is 652 bytes with SHA-256
`14b6b8acce98bac4a77bc4e79abd8be1da7ef2a416f982fb65da2603e406e8df`.
On E.T.O. 13, the path is

    :E.T.O.:Tools - Objects:N&C Tools:TCP/IP:MacTCP Developer Tools:802 LAP:objFolder:LAPAsmUtil.a.o

The reader selects only the GetA0 module. The test executes no network
code from the sample. The C source uses the same approach as the
sample's LAP802Arp.c, line 108. Apple's MacApp 3.0.1 UBusyCursor.cp,
line 263, uses a related SDK accessor, GetParmBlockPtr. A separate
comparison of both accessors across four expressions for the preceding
longword and six optimization settings produced 42 or 46 bytes per
wrapper. The CD entries are 22 or 28 bytes.

To repeat the comparison with the compiled objects, use the same
`$run` and `$obj` as above and set `$libraries` to the SDK library folder.

```powershell
python -B tools/otmatch/check_mac_callbacks.py --object $obj --self-test `
    --model-object "$run/callbacks/callbacks.o" --lap-object "$libraries/LAPAsmUtil.a.o"
```

The three 42-byte procedures compile to a 390-byte MPW object with
SHA-256 `5e57984d1da3137a4ea9d880639b0b999af0111c712a6419a5c21a9340b655aa`.
The 15 ordinary comparisons vary the task address, interrupted A5 and
current application. They check the C workers' arguments, stack balance,
saved state, application memory and simulated service calls.

**The register saves differ.** When the test deliberately changes D3
after the worker returns, all three disc wrappers restore it and all
three C models leave the changed value in D3. The C compiler relies on
the worker to preserve it. This is one reason to keep the experimental
object out of the application. The checker also requires rejection of
a truncated model, a truncated utility object and use of the model as
an exact replacement.

### Symantec callback comparison

The Symantec C and C++ tools supplied with E.T.O. 13 accepted the
parameter pragma used by the MPW headers. I compared PacketRetrace and
ConfigCompletion with the pragma on the definition, on the preceding
prototype and omitted. For each compiler and setting, the three object
files were identical. Across all 36 procedures tested with `-O all`,
`-O none` and `-S`, the entry read its argument from the stack at
A6 + 8. Even the smallest PacketRetrace and ConfigCompletion results
were 40 and 38 bytes respectively. ModelRetrace uses the same
calling convention as PacketRetrace and was not tested separately.
These results apply to the MPW tools. They cannot identify the
standalone THINK C IDE output.

## The older SDK entry

The older MPW Pascal interface has a SetUpA5 helper that saves A5 and
reads the current application from low memory. The test deliberately sets
that location to a different value from the one in the task record. The
disc entries all use the task's own saved value. The MPW C headers also
define the timer procedure pointer with no explicit parameter. The
[compiler trials](mac-build.md#compiler-evidence) did not produce the
three entry sequences from ordinary C.

## Legend list callback

The [list checker](../../tools/otmatch/check_mac_list.py) uses the linked
Management resource and jump table, plus the disc's six-byte LDEF 1.
It runs independently of these three callback tests. Both checks are
available through `MAC_CHECK_68K=1` in the [Mac build](mac-build.md).

```powershell
python -B tools/otmatch/check_mac_list.py --build "$run" --self-test
python -B tools/otmatch/check_mac_list.py --build "$run" --definition "$run/list/LDEF-1.bin" --self-test
```

ManageLegends passes its Pascal cell procedure through slot 0bb2.
InstallLegendList obtains LDEF 1 and writes that address at offset two
before it creates the list. The first word remains intact. The test
executes the updated resource until it reaches the slot, simulates the
loader dispatch to LegendCell in CODE 16, and checks the highlight and
close messages. The Pascal callback removes 20 bytes of arguments.
RemoveLegendList clears the address before releasing the resource.

Twelve list lifecycles cover the default and custom list definitions,
scrolling on and off, and three sets of selection flags. The run matching
the game enters ManageLegends immediately after dialog creation. The
others call InstallLegendList with synthetic parameters. Toolbox calls
are simulated. Four negative controls alter the caller, write offsets
or draw procedure. The optional `--definition` flag repeats the cases
with a separately rebuilt LDEF after checking its equality to the disc.
The [MacApp build](mac-build.md#building-the-list-definition) supplies
this flag automatically with `MAC_CHECK_68K=1`. All twelve lifecycles
passed with each definition. Only generation and byte comparison of
the template contribute to program coverage.

The original resource has a zero address before installation. Symantec's
THINK Project Manager on E.T.O. 13 also has a six-byte LDEF with the same
initial content, under resource ID 256. This supports the interpretation
as a reusable dispatch record. It cannot identify a compiler or provide
a source for the game's own LDEF.
