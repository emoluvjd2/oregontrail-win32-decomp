# License scope and third-party notice

This repository is not distributed under a single blanket license.

## Project-authored material

A license applies only to a file that carries an explicit SPDX license
identifier or is listed in a file-specific license manifest. No file is
licensed merely because it appears in this repository.

Eligible project-authored material may include independently written build and
matching automation, analysis utilities and tests, repository maintenance
tools, and original documentation. Any license grant applies only to material
owned by the named author or contributor. Third-party dependencies remain under
their respective licenses.

## Reconstructed and target-derived material

Unless a file explicitly states otherwise, no license is granted by this
project for the following material.

- reconstructed or decompiled target-program source
- target-derived assembly, symbols, types, constants, strings, tables, or data
- original executable, debug, SDK, asset, or toolchain files
- generated exports or files containing material from the target
- material carrying a separate third-party notice.

This includes the recovered sources under `src/otwin32/`, `src/otwin16/`,
`src/otmac/`, `src/otmac10/`, `src/otmac12/` and `src/otdos/`, the function manifest under
`tools/otmatch/`, and the addresses and sizes reported in `build/report.json`,
all of which are derived from the shipped binaries.

It also includes `src/genus/`. Those files were reconstructed from compiled
code in the DOS games and in an older release of the GX and PCX libraries by
Genus Microprogramming, Inc. They reproduce its instructions, tables, version
strings and copyright notice. The notice reads "1988-92, All Rights Reserved".
This project has no permission from the rights holder and grants no license.

The project makes no claim of ownership over *The Oregon Trail* or other
third-party material and cannot grant permission on behalf of its rights
holders.

## Required external material

The relevant target requires external software that this project does not
distribute and cannot license to you. This includes the following inputs.

- the original `Oregon32.exe` and `OREGON32.DLL`
- Microsoft Visual C++ 4.0 for Windows 95, Borland tools for Windows 3.1 and DOS,
  Microsoft Macro Assembler 6.11c for the DOS graphics libraries,
  or the MPW toolchains for Macintosh
- the original disc files for the selected platform.

Obtain and use these only if you are legally entitled to.

## Trademarks and affiliation

This is an unofficial project. It is not affiliated with, sponsored by, or
endorsed by MECC, The Learning Company, Houghton Mifflin Harcourt, Microsoft,
Genus Microprogramming or any other rights holder. All names and marks remain the property of their
respective owners.
