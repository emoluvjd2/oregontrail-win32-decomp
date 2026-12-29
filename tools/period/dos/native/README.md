# Simulated PC for Borland's DOS tools

Several of Borland's tools are DOS programs, which 64-bit Windows cannot start. This small program runs them straight from the Windows command line, so the Windows 3.1 and DOS builds need no DOS emulator.

It simulates just enough of a PC of the time: a 386 processor, the DOS file and memory calls, and the memory service (DPMI) that Borland's larger tools use. Borland's own compilers and linkers still produce every byte of the games.

There is nothing to set up. The first build that needs it compiles the C files in this folder into `local/dos.exe` with the `gcc` from MinGW-w64. Set `HOST_CC` if `gcc` is not on your path.

To check a result without this program, the same tools can run in [DOSBox-X](../../README.md#build-with-period-emulators).

## Run a tool

Start it in the folder that holds the tool and its files.

```bat
dos.exe TLINK.EXE @link.rsp
```

- The current folder is drive C, and the tool can see nothing else.
- The tool's exit code becomes the program's exit code.
- `DOS_DATE=12/22/1992` sets the date that one tool sees. Your computer's clock stays unchanged.
- `DOS_TRACE=1` lists the system calls on standard error.

It runs command-line tools and the `/b` build of the Borland C++ editor. It has no screen or keyboard, so a program that waits for a key stops with an error. It cannot run the games.

## Why there is a mouse

The Windows 3.1 game needs Borland's editor to build it, because the editor writes slightly different debug records from the command-line compiler. The editor saves the mouse driver's state in the same memory that its compiler uses later. In one place that compiler reads memory before setting it, and what it finds there can change an instruction. With no mouse, one function came out two bytes longer. The simulated mouse reports the same values as DOSBox-X, and all the files match.

## Files

| File | Contents |
| --- | --- |
| [cpu.c](cpu.c) | The processor |
| [dpmi.c](dpmi.c) | Protected mode and the memory service |
| [dos.c](dos.c) | Files, folders, memory and starting programs |
| [main.c](main.c) | The BIOS, the mouse and startup |
| [pc.h](pc.h) | Shared declarations |
