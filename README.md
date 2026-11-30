# lean-ftl

[![Push build](https://github.com/sebastien-riou/lean-ftl/actions/workflows/push.yml/badge.svg)](https://github.com/sebastien-riou/lean-ftl/actions/workflows/push.yml)
[![Documentation Status](https://readthedocs.org/projects/lean-ftl/badge/?version=latest)](https://lean-ftl.readthedocs.io/en/latest/?badge=latest)

Minimal flash translation layer meant for embedded systems (wear leveling + anti tearing).

Main features:
- Anti-tearing is exhaustively tested via a dedicated emulator
- Avoid fragmentation
- Support transactions
- Support high number of updates (see [small areas](https://lean-ftl.readthedocs.io/en/latest/design.html#design-small)): no rollback and no loss of data after any sequence of power cuts, a design checked by an exhaustive model checker (`test/log-model`); the log can be a ring of up to 128 pages to raise the number of updates further
- Data of many pages, with partial updates and transactions (see [large areas](https://lean-ftl.readthedocs.io/en/latest/design.html#design-large)): an update rewrites only the pages it touches, with the same guarantee as small areas and a checksum of the whole data
- Easily portable to new MCUs / new flash chips
- [Documentation](https://lean-ftl.rtfd.io), [threat model](THREAT-MODEL.md) and [issue tracker](ISSUES.md) available
- Bounded execution time: every operation's worst case follows from the configuration, and after the first access a write to a regular area costs the same whatever the NVM holds (see O5 in the [threat model](THREAT-MODEL.md))
- Few requirements on the flash, stated in one page: [Flash requirements and assumptions](https://lean-ftl.readthedocs.io/en/latest/flash.html); regular areas do not depend on the erased value, small and large areas need erased bytes to read 'FF'

The library is independent of any NVM controller, porting it to a new MCU means providing 3 simple "accessor" functions, and an error handler:
- nvm_erase
- nvm_write
- nvm_read
- error_handler, called on fatal errors; it shall not return

NOTE: tests are provided to verify the correct implementation of the accessors; what they must guarantee, and what they need not, is on the [Flash requirements and assumptions](https://lean-ftl.readthedocs.io/en/latest/flash.html) page.

## Tested devices

The whole test suite passes on the devices below. On a board it runs as a
[lean-bsp](https://github.com/sebastien-riou/lean-bsp) application, and the accessors are provided
by lean-bsp: each board support package holds the ones of its flash, in `src/bsp_nvm.c`, ready to
be used as they are or as a starting point for another board.

| Device | Board | Core | Flash the tests run in | Write unit / erase unit | Accessors |
|---|---|---|---|---|---|
| STM32U5xx | NUCLEO-U5A5ZJ-Q | Cortex-M33 | internal flash, bank 2 | 16 B / 8 KB | [lean-bsp-nucleo-u5a5](https://github.com/sebastien-riou/lean-bsp-nucleo-u5a5) |
| STM32L5xx | NUCLEO-L552ZE-Q | Cortex-M33 | internal flash, bank 2 | 8 B / 2 KB | [lean-bsp-nucleo-l552](https://github.com/sebastien-riou/lean-bsp-nucleo-l552) |
| RP2350 | Raspberry Pi Pico 2 | Cortex-M33 and Hazard3 (RISC-V), each tested | W25Q32RV serial flash, upper 2 MB | 8 B / 4 KB | [lean-bsp-pico2](https://github.com/sebastien-riou/lean-bsp-pico2) |
| M5531 | NuMaker-M5531 | Cortex-M55 | internal flash, APROM bank 1 | 8 B / 8 KB | [lean-bsp-numaker-m5531](https://github.com/sebastien-riou/lean-bsp-numaker-m5531) |
| Linux | none: native execution | host | RAM, with simulated power cuts | set at build time | `target/linux`, in this repository |

- The power cuts are simulated on Linux only; a board runs the same suite without cutting its power.
- How to run the suite on a board is in `test/HWBRIDGE.md` ("Run the test suite with lean-bsp"); what each
  flash provides, read from its vendor documentation, is in [FLASH.md](FLASH.md).
- The release package holds *device libraries* built from those accessors, for the parts whose flash is
  internal: lean-ftl and the accessors in one archive, with a header that gives the geometry (see
  [Device libraries](https://lean-ftl.readthedocs.io/en/latest/using.html#using-device-libraries)).

Release package contains binaries for the following platforms:
- ARM Cortex-M:
    - M0
    - M3
    - M4
    - M7
    - M23
    - M33
        - STM32U5A5xJ (`stm32u5a5xj`, includes accessors for the whole 4 MB of internal flash)
        - STM32L552xE (`stm32l552xe`, includes accessors for the whole 512 KB of internal flash)
    - M35P
    - M52
    - M55
        - M5531H2LJAE (`m5531h2ljae`, includes accessors for APROM bank 1)
    - M85
- RISC-V:
    - RV32IMC
- Linux (includes RAM based accessors, for test and development purposes)

## Documentation

[Full user documentation](https://lean-ftl.rtfd.io) is hosted on readthedocs.

## Developer info

### Local build
You need CMake and arm-none-eabi or riscv-none-elf toolchain in your path.

```
./buildit on/linux debug
```

Notes: 
- replace `linux` by any other file in the `on` folder to target another platform.
- replace `debug` by `minSizeRel` to build with size optimizations.

### Local test
```
./testit on/linux debug
```

Note: this does not work with embedded targets: they run the test suite through lean-bsp, see [Tested devices](#tested-devices).

### Make a new release
Release are created for each tag formatted as `v*.*.*`
```
./publish-release v1.2.3
```

### Make the doc
You need Doxygen and Graphviz (`dot`) in your path, and the Python dependencies installed once with `pipenv install`.
```
./build-doc
```

## Funding

This project is funded through [NGI0 Commons Fund](https://nlnet.nl/commonsfund), a fund established by [NLnet](https://nlnet.nl) with financial support from the European Commission's [Next Generation Internet](https://ngi.eu) program. Learn more at the [NLnet project page](https://nlnet.nl/project/LeanFTL).

[<img src="https://nlnet.nl/logo/banner.png" alt="NLnet foundation logo" width="20%" />](https://nlnet.nl)
[<img src="https://nlnet.nl/image/logos/NGI0_tag.svg" alt="NGI Zero Logo" width="20%" />](https://nlnet.nl/commonsfund)

## Other project worth checking out
The projects listed here are like `lean-ftl`: open-source and independant of any hardware / OS.

- Specialized file systems (more flexibility than lean-ftl):
    - [littleFS](https://github.com/littlefs-project/littlefs)
        - It provides anti-tearing and wear leveling.
        - It can detect 'bad blocks' and work around them.
        - Not sur it supports transaction but one can argue that a file is equivalent to a lean-ftl area. In that sense, it does.
        - Not sure if it suffers from fragmentation or not.
        - Not sure how it compares to lean-ftl in terms of performances.
        - Consider it if you prefer having a file systems rather than manipulating your variables directly.
    - [reliance-edge](https://github.com/tuxera/reliance-edge)
        - Similar functionality as littleFS
        - Commercial support available
        - Did not find documentation on how it works.
- Key-Value storage systems (less flexibility than lean-ftl):
    - [FlashDB](https://github.com/armink/FlashDB)
        - It provides anti-tearing and wear leveling.
