.. _flash:

Flash requirements and assumptions
==================================

This page states in one place what *lean-ftl* requires from the NVM an area lives in, what it
deliberately does not rely on, and what it assumes about a write or an erase interrupted by a
power loss. The statements are numbered (R, N, T) so that the other documents can cite them.

They apply per area, that is per the :c:type:`lftl_nvm_props_t` the area is registered with. A
flash with sectors of several sizes is used through a region where they are all the same, or
through callbacks that present one. What each supported target provides, read from its vendor
documentation, is in `FLASH.md <https://github.com/sebastien-riou/lean-ftl/blob/main/FLASH.md>`_
in the repository.

Terms: the *write unit* and the *erase unit* are the smallest program and erase operations the
NVM supports (see the key concepts of the :doc:`introduction`); the *erased value* is what a byte
reads after an erase; a *weak unit* is a write unit or an erase unit whose program or erase a
power loss interrupted.

.. _flash-required:

Required
--------

**R1. One erase size for the whole area.**
``erase_size`` is the erase unit of the whole area. The area starts on an erase unit and is made
of whole erase units; :c:type:`nvm_erase_t` is asked to erase ``n_pages`` consecutive units in one
call. Enforced by :c:func:`lftl_register_area` (:c:macro:`LFTL_ERROR_BAD_CONFIG`); whether the
value matches the hardware is not checkable (R8).

**R2. One write size.**
``write_size`` is the write unit of the whole area: a power of two, dividing ``erase_size``, at
most :c:macro:`LFTL_WU_MAX_SIZE` (128 bytes). The data of a regular area is whole write units. On
flash with ECC, ``write_size`` is at least the ECC codeword, so that each meta-data item of a
regular area, and each marker, confirm and certificate of a small area, is one codeword; the meta
field of a record of a small area and the entry of a log pair may span several, and are validated as a
whole. Enforced by registration (:c:macro:`LFTL_ERROR_BAD_CONFIG`,
:c:macro:`LFTL_ERROR_WU_SIZE_TOO_LARGE`), except the ECC part.

**R3. An erased write unit accepts one program of any value.**
*lean-ftl* programs each write unit at most once between two erases, whole units only, aligned,
possibly several units per call (R10), with one exception that only a flash declared with
``zero_overwrite`` gets, in regular areas: a program of all zeros over a word a power cut left
weak, or over the version of a slot the scan tombstones (N3). The source may be unaligned RAM, or NVM that does
not overlap the destination (:c:type:`nvm_write_t`).

Erased means that nothing programmed the unit since its erase, whatever it reads. A unit that
another tool programmed with all ``0xFF`` reads erased but is not: on a NUCLEO-U5A5ZJ-Q it
refused every later program but all zeros, and the next update of a small area failed with
:c:macro:`LFTL_ERROR_LOW_LEVEL_WRITE`. So nothing but *lean-ftl* programs inside an area, and
anything that writes an image of one back (the restore of a snapshot, the production programming
of a pre-built image, a firmware update that copies pages) erases its pages first, then programs
only the write units that are not all ``0xFF``.

**R4. Reads of any byte range.**
Any size at any alignment, through the memory map or :c:type:`nvm_read_t`, without side effect on
the content.

**R5. Completed operations are durable and independent.**
A program or an erase that returned success reads its value until the next erase of its unit and
is not disturbed by operations on other units. Failures are reported by the return code of the
callback: *lean-ftl* does not retry, verify or time out. Where the hardware does not verify, the
callback should (the STM32 callbacks of the lean-bsp BSPs check the flash's error flags after each
operation, clearing them before it so that a refused one cannot poison the next, and read back
what they programmed).

**R6. Small and large areas only: erased bytes read 0xFF.**
Free positions, of records and of log pairs, free certificates, the erased-data checksum of
:c:func:`lftl_erase_all` and, in a large area, a chunk never written are recognised by that
value. Regular areas do not need it (N1).

**R7. Flash with ECC.**
The write unit is at least the ECC codeword (R2). A double-bit error raises an NMI on the STM32L5
and STM32U5: the handler clears the flag and returns, so that the read completes and *lean-ftl*
rejects the content; a handler that loops or resets hangs the device at every boot. On the STM32U5
a pending single-bit correction flag masks the next NMI and must be cleared promptly. See T5.
For a small or a large area the read callback must also leave, in the write unit that faulted, a
value that is neither all ``0xFF`` nor all ``0x00``: the unit then counts as started and proves
nothing.

**R8. The configuration is static and matches the hardware.**
``write_size``, ``erase_size``, the area and its data size are compile-time constants, never read
from the NVM. Registration checks that they are consistent with each other, not that they are
true.

**R9. Small and large areas only: a refused program is reported as such.**
A write unit a power cut left weak can read erased and still be refused by a flash that checks
before it programs (PROGERR on the STM32L5 and STM32U5). The write callback then stops and
returns :c:macro:`LFTL_NVM_STATUS_REFUSED`, having programmed nothing at or above the refused
unit: the units of the call below it may be programmed (R10), as a power cut at the refused unit
would have left them, and the area steps over the position that holds it. Any other failure is
fatal, as everywhere. A flash that does not check programs over the weak word, which for the
words of zeros a small area writes there is harmless.

**R10. The write units of one call are programmed one at a time, in ascending order.**
When :c:type:`nvm_write_t` is asked for several write units, it programs them from the lowest
address up, each write unit by a program operation of its own, which has ended before the next one
starts. A power cut during the call then leaves the units below the one being programmed with
their value for good, that one unit weak, and the units above it untouched (T1). This is the only
outcome the tearing simulation of the tests and the model checker produce, so it is the only one
the anti-tearing results cover. A program operation that takes several write units at once, such
as the page program of a serial flash or a multi-word program, has all of them in flight together:
a cut could leave every one of them weak, in no particular order. Not checkable by the library.
The callbacks of the four targets below program one write unit per operation: a quad-word on the
STM32U5, a double word on the STM32L5, one 64-bit program on the M5531, one page program of 8
bytes on the Pico 2.

.. _flash-not-relied-on:

Not relied on
-------------

**N1. The erased value, in regular areas.**
Any stable value works: 0x00, 0xFF or another. Checksums are computed from the data as it reads
back, so an erased slot never passes as valid whatever its erased value. Two places look at
``0xFF`` and are safe with any other value: a version word reading ``0xFFFFFFFF`` is skipped as
"no version" (a shortcut, the checksum would reject it anyway), and the scan sets a torn slot aside only
when its last meta-data word reads all ``0xFF`` (otherwise the slot is kept, the safe
side). Small and large areas do need ``0xFF`` (R6).

**N2. Bit- or byte-granular programming.**
Whole write units only, up to 128 bytes. A flash that programs 16 bytes at a time is as good as
one that programs single bits.

**N3. Overwriting or re-programming a write unit.**
Between two erases a write unit is programmed once; nothing is written over programmed cells,
which is what makes flash that refuses to program a non-erased word (STM32L5, STM32U5) work as is.
One exception is opt-in. A flash whose manual documents the program of all zeros over a programmed
word (the STM32L5 and STM32U5 do; the M5531's does not say; the W25Q32RV's specifies programming
for erased locations only) can be declared with ``zero_overwrite`` in :c:type:`lftl_nvm_props_t`:
*lean-ftl* then *pins*, at the first access to a regular area after a reset, the one word a power
cut can leave weak, programming its write unit to zeros so that no later boot decides otherwise
about it. It never re-programs a unit that already reads all zeros: the STM32L5 and STM32U5 refuse
that program with PROGERR and program nothing, measured on both. Left false, the value of a zeroed
initializer, *lean-ftl* never programs a unit that is not erased, and the scan of a regular area
writes nothing. Small areas do not use ``zero_overwrite``: they only program write units that read
erased, their scan writes nothing, and the repair it may leave to do programs erased units only
(:ref:`design-small-scan`). They rely on one thing about zeros that is an inference, not a
measurement: a program of all zeros that returns over a partially programmed unit, one that read
erased, leaves solid zeros (:ref:`design-small-checked`).

**N4. Advanced features and figures.**
Read-while-write, suspend and resume, hardware verify, CRC or all-one checks, program and erase
times, endurance figures. Wear is the application's budget, with the wear-leveling factor it
chooses.

**N5. The data value and the order of operations across units.**
All-``0xFF`` data is written like any other value. Nothing depends on the order in which units
are erased or programmed beyond R5, and R10 within one write call.

.. _flash-tearing:

Tearing
-------

The anti-tearing argument of the repository's ``THREAT-MODEL.md`` rests on this model of what a
power loss leaves. These are assumptions about the physics of flash cells, not statements found in
vendor documentation: the four manuals read for ``FLASH.md`` say only that the content being
accessed is "not guaranteed" (STM32), "may become corrupted" (W25Q32RV) or nothing (M5531).

**T1. A cut affects only the unit being written.**
The write unit being programmed, one at a time (R10), or the erase unit being erased at that
instant may end in any state; every other unit keeps its content.

**T2. A weak write unit may read anything, and may read all erased later.**
Its cells got about the same partial charge, so the unit sits near the read threshold as a whole.
It may read complete, partially programmed or all erased, differently from one read to the next,
and since charge only leaks it drifts toward reading erased: a unit that read partially or even
fully programmed at one boot may read all erased at a later one.

**T3. Exception: at least 16 programmed bits, once read correctly.**
If the data written has at least 16 programmed bits (a Hamming weight of 16 or more in programmed
cells) and the weak unit once read correctly, it may later read incorrectly but never all erased.
Regular areas rely on it for one case, their ``checksum2`` read complete at one boot and erased
at a later one (:ref:`design-residual`); small areas do not rely on it at all. Three consequences
for regular areas. A 32-bit checksum alone does not guarantee the weight (about 16 programmed bits
on average, often fewer). The zero padding that fills an 8- or 16-byte meta-data item supplies it
on the STM32L5 and STM32U5; 2-byte write units (the Linux test geometry) do not get it.
On flash with ECC, "read correctly" includes a corrected single-bit error: the first cell that
flips is invisible to the software.

**T4. A weakly erased unit may read all erased, then not.**
Yes, this is assumed. An interrupted erase can leave cells just over the threshold on the erased
side. Charge loss moves them further toward erased, but programming other words in the same erase
unit (program disturb) and repeated reads (read disturb) push them back, so a unit that read all
erased at one boot may show programmed bits at a later one, especially once words are programmed
around them. *lean-ftl* therefore never trusts a unit because it reads erased: a regular area
erases the next slot before every write, and a rollover of a small area erases the unit it enters right
before its first record is programmed, whatever that unit reads, and never on the strength of a
flag written earlier. A log unit of a small area is written only in the session that erased it,
or under a certificate that session left in the log unit before it; a pool unit of a large area is
erased when the head enters it, whatever it reads. Small and large areas assume one thing that
T4 does not say: an interrupted erase of cells that were already erased leaves them erased. It
held in 40 interrupted erases out of 40 on one STM32U5A5 (:ref:`design-small-checked`).

**T5. Flash with ECC.**
A weak unit may fault (NMI) instead of returning a value (R7). An erased line with two flipped
bits is not detected (STM32L5 reference manual 6.3.2, STM32U5 7.3.2), so a weakly erased unit can
read a stray value without any fault. A single-bit correction hides one flipped cell (T3).

.. _flash-targets:

Per target
----------

.. list-table::
   :header-rows: 1

   * - Target
     - Write unit
     - Erase unit
     - ECC
     - Programming a non-erased unit
     - Detecting a weak word
   * - STM32U5 (``lean-bsp-nucleo-u5a5``)
     - 16 bytes
     - 8 KB
     - 9 bits per 128, NMI on double error
     - Refused, except all zeros
     - No margin read; ECC correction flag, one-sided
   * - STM32L5 (``lean-bsp-nucleo-l552``)
     - 8 bytes
     - 2 KB (dual-bank mode)
     - 8 bits per 64, NMI on double error
     - Refused, except all zeros
     - No margin read; ECC correction flag, one-sided
   * - M5531 (``lean-bsp-numaker-m5531``)
     - 8 bytes (64-bit program; the flash programs 4)
     - 8 KB
     - none mentioned
     - not specified; the write callback refuses a unit that does not read erased
     - None documented
   * - Pico 2, W25Q32RV (``lean-bsp-pico2``)
     - 8 bytes (the flash programs 1 to 256)
     - 4 KB
     - none
     - outside the specification; the write callback refuses a unit that does not read erased
     - None: no ECC, no failure status

No target documented here offers a margin read, that is a read against a tighter threshold, so
none can prove that a programmed word is not weak: T2 and T3 remain assumptions on all of them.
On the STM32L5 and STM32U5 a read that needed a single-bit ECC correction sets the ``ECCC`` flag
of ``FLASH_ECCR`` and records the address. A hit means a cell of that word has already crossed
the threshold; no hit proves nothing. Only the first error is recorded until the flags are
cleared, and the read must reach the flash array, not the instruction cache or the flash
interface's read buffer. The STM32U5's ``FLASH_OPSR``, which names a program or erase interrupted
by a reset, is cleared by a brownout reset, so it records nothing across a power cut. The M5531's
"all one verification" checks that a range reads blank after an erase. The W25Q32RV reports only
that an operation has ended (``BUSY``), not whether it succeeded.

The evidence, with the sections of each document, is in
`FLASH.md <https://github.com/sebastien-riou/lean-ftl/blob/main/FLASH.md>`_.
