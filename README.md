# Project 3 - Testing and Diagnosis

This project is a simple BIST simulator for a few ISCAS benchmark circuits. The idea is to generate test patterns with a 32-bit LFSR, apply them to the circuit, compact the responses with a 16-bit ORA, and then use the same flow to measure stuck-at fault coverage.

The code runs on these benchmark circuits:

- `c17`
- `c432`
- `c499`
- `c880`
- `c1355`

For each circuit, the program reports:

- the good-circuit signature after 100 patterns
- the total number of modeled stuck-at faults
- how many of those faults are detected
- fault coverage
- theoretical and observed aliasing

## What the project does

The BIST flow used here is:

1. Generate scan-in bits with a 32-bit TPG.
2. Load those bits into the circuit in primary-input order.
3. Evaluate the circuit response.
4. Shift the outputs into a 16-bit ORA in the required order.
5. Repeat for 100 patterns.

After the good circuit is simulated once, the same 100-pattern sequence is reused for fault simulation. Faults are simulated in packed groups of 64 so the program stays efficient while still updating the ORA in the correct serial order.

## BIST configuration

- TPG polynomial: `x^32 + x^22 + x^2 + x + 1`
- ORA polynomial: `x^16 + x^15 + x^13 + x^4 + 1`
- TPG seed: `10101010101010101010101010101010`
- ORA seed: `0000000000000000`
- Scan-in order: lowest-numbered PI to highest-numbered PI
- Scan-out order: highest-numbered PO to lowest-numbered PO
- Number of patterns: `100`
- Fault packing width: `64`

## Project structure

```text
project 3/
|-- ISC File/
|   |-- c17.isc
|   |-- c432.isc
|   |-- c499.isc
|   |-- c880.isc
|   `-- c1355.isc
|
|-- Outputs/
|   |-- bist_results.txt
|   `-- json outputs/
|       |-- c17.json
|       |-- c432.json
|       |-- c499.json
|       |-- c880.json
|       `-- c1355.json
|
|-- SCR/
|   |-- ans.cpp
|   |-- fault_work.cpp
|   |-- converter.py
|   |-- json.hpp
|   |-- preprocessed.cpp
|   |-- ans.exe
|   |-- ans_test.exe
|   |-- run_out.txt
|   `-- run_err.txt
|
|-- .gitattributes
`-- README.md
```

## Main files

- [SCR/ans.cpp](/d:/project%203/project%203/SCR/ans.cpp:1) contains the main driver, circuit loading, levelization, fault list generation, and final reporting.
- [SCR/fault_work.cpp](/d:/project%203/project%203/SCR/fault_work.cpp:1) contains the TPG, ORA, good-circuit simulation, and packed fault simulation logic.
- [SCR/converter.py](/d:/project%203/project%203/SCR/converter.py:1) is a helper script related to the JSON conversion flow.
- [Outputs/bist_results.txt](/d:/project%203/project%203/Outputs/bist_results.txt:1) stores a saved run summary.

## How to build and run

Compile:

```powershell
g++ SCR\ans.cpp -std=c++17 -O2 -o SCR\ans.exe
```

Run from the project root:

```powershell
.\SCR\ans.exe
```

If you want to save the output:

```powershell
.\SCR\ans.exe > SCR\run_out.txt 2> SCR\run_err.txt
```

## Current results

The following values come from [Outputs/bist_results.txt](/d:/project%203/project%203/Outputs/bist_results.txt:1).

| Circuit | #Faults | #Detected | Coverage | Good ORA Signature |
|---|---:|---:|---:|---|
| c17 | 34 | 34 | 100.0000% | `0x405D` |
| c432 | 864 | 786 | 90.9722% | `0xBDF7` |
| c499 | 998 | 880 | 88.1764% | `0xFEC0` |
| c880 | 1760 | 1552 | 88.1818% | `0x73C3` |
| c1355 | 2710 | 2357 | 86.9742% | `0xFEC0` |

The theoretical aliasing probability for the 16-bit ORA is:

```text
P(alias) = 2^-16 = 1 / 65536 ~= 1.525879e-05
```

In the saved results, the observed aliasing is `0` for all five circuits.

## Debugging help

For `c17`, the program prints extra debug information for the first two patterns:

- the scan-in vector
- the circuit outputs
- the ORA state after each shifted output bit

That makes it easier to check whether the scan order, LFSR behavior, and ORA updates are working the way you expect.

## Notes

- The simulation is deterministic as long as the seeds, scan order, and bit mapping stay the same.
- The current implementation builds one `SA0` fault and one `SA1` fault per modeled node in the JSON netlist.
- Fault coverage is computed as `detected_faults / total_faults`.
