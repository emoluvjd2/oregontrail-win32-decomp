# Recovery and verification

Each Windows target is compared against the full original files. The Win95 executable and DLL additionally have 788 and 69 function checks respectively. All 857 checks require the same original address and the same unmasked bytes in the final products. The separately linked review DLLs permit documented relocation operands during development.

## CD hashes

| Original | SHA-256 |
| --- | --- |
| Oregon32.exe | `c81585430a7918f64e4f1af13177c4b533a42179b508c43bb2ab5bcced24c35f` |
| OREGON32.DLL | `44982bcff6a5339e99e43ac07d4f41c144f1ab634deb8eba55f59afc0f06000d` |
| OREGON.EXE | `23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724` |
| OREGONSP.DLL | `54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b` |
| Mac application resource fork | `833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c` |

The [full-file checker](../tools/otmatch/verify_cd_images.py) accepts paths to the four Windows products. The [Mac build](recovery/mac-build.md#verified-coverage) checks the full resource fork. All 28 program resources match, including 709 game routines occupying 172,044 bytes. The 395 remaining resources come from the original disc and have no effect on the program total.

## Borland debug records

The Windows 3.1 control link reproduces the first 4,119,552 bytes of OREGON.EXE. Its symbols occupy 1,099 excess bytes. The reconstruction declares shared storage with static members. Borland records additional class types and members. The IDE also emits its own type and ordering for some declarations, including the implicit selector helper. The difference combines these effects.

The [pre-link step](../tools/otmatch/win16/link_bc31_declarations.py) works on private copies of the compiler objects. It verifies the shared members against their imported types, removes the extra class declarations, assigns the two selector types and rebuilds declaration ordering and indices. TLINK and RLINK then produce the entire 4,624,766-byte file. No original debug directory is attached to this match. The control and converted outputs remain separate so the [audit](../tools/otmatch/win16/check_bc31_declarations.py) can check their differences.

## Source evidence

The [source review](recovery/source-hygiene.md) covers recovered and inferred names, comments in long methods and the effects of typedefs and pragmas under each compiler. The [layout audit](recovery/win95-layout-checks.md) reduced the number of Win95 size and offset checks from 131 to seven.

The Win16 debug records identify many original names and source locations. The OREGON.RC text embedded in the Win95 executable also preserves resource names. A matching output can arise from different identifiers, equivalent compiler flags and different C expressions. Comments document behavior and reconstruction choices.

The Windows [three sprite loops](recovery/win95-sprite-loops-2026-12-14.md) use readable inline assembly in both ports. C++ owns clipping and setup. Each Mac control has its own linked copy of the required MPW library routines. MPW C supplies 697 game routines and six pixel tables. The remaining [12 assembly procedures](recovery/mac-assembly-review.md) cover 7,418 bytes, including the [four Animator transfers](recovery/mac-animator-transfers.md). The C alternatives remain available for behavioral checks.

## Local audits

Run these from the repository root. The last check uses the Python packages `tree-sitter` and `tree-sitter-cpp`.

```powershell
python -B tools/otmatch/check_source_trees.py
python -B tools/otmatch/check_readability.py
python -B tools/otmatch/check_comments.py --all
```

The source checks cover platform-local includes and the project tokens `extern`, `register` and `reinterpret_cast`. They do not scan third-party SDK headers. The default comment inventory finds comments before or inside all 671 Windows definitions spanning ten or more lines. The expanded inventory includes Mac C and reports each platform separately. Comment presence alone cannot establish clarity or historical wording.
