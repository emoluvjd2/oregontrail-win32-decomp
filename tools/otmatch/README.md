# Build and comparison tools

Start with the [build guide](../../src/README.MD). Each driver invokes the matching compiler and checks its own outputs.

* [Windows 95](build-release-win32.ps1) builds the comparison DLLs, then links the products from the [product manifest](vc4-exe-product-sources.txt). The [function manifest](functions.vc40-real-cpp.csv) maps both shipped images. The [report generator](gen_decomp_dev_report.py) uses the final unmasked results and [per-function instruction counts](win32-progress.csv).
* [Windows 3.1](win16/build-release-win16.py) assembles the recovered compiler units, builds both links and checks the [debug declarations](win16/check_bc31_declarations.py).
* [Macintosh](build-release-mac.py) runs the offline compilers, links code and data and produces a [resource map and inspection fork](../../docs/recovery/mac-build.md).

Both Windows drivers read the original English messages with [cd_messages.py](cd_messages.py). It checks the CD image digest before looking up text. The Win95 build expands the message names in private source copies under the output directory. A forced include changes VC4 code generation in 40 of the tracked functions. The DOS build substitutes the same named constants while staging source files, preserving Borland's header list and line numbers. The Mac build reads two button faces and two alerts from the local resource fork. None of these steps imports executable instructions.
