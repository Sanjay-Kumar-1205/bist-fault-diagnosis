# Companion Report for ECE Project 3

## Student Submission Note

This document is provided as a companion explanation of the program in case a full live code review is not possible. It summarizes the structure of the solution, the main algorithms used, the input and output files, and the meaning of the reported results.

## 1. Project Objective

The goal of this project is to implement a Built-In Self-Test (BIST) style simulation flow for benchmark combinational circuits. The program reads benchmark circuits, applies pseudorandom test patterns, compresses the fault-free responses into a compact signature, simulates stuck-at faults, and reports fault coverage and aliasing behavior.

The design uses two main BIST blocks:

- A Test Pattern Generator (TPG) that produces the scan-in bits.
- An Output Response Analyzer (ORA) that compacts circuit outputs into a final signature.

The project processes the benchmark circuits `c17`, `c432`, `c499`, `c880`, and `c1355`.

## 2. Program Organization

The implementation is organized into three main source files.

### `SCR/converter.py`

This script converts the original `.isc` benchmark descriptions into `.json` files. The JSON representation is easier for the C++ simulator to parse because each node can be stored with a node id, gate type, and list of input ids.

### `SCR/BIST.cpp`

This is the main driver of the project. It performs the following tasks:

- Creates the output directories.
- Loads each benchmark circuit from `DATA/Outputs/json outputs/`.
- Builds an internal graph of the circuit.
- Finds and sorts primary inputs and primary outputs.
- Levelizes the graph so gates are evaluated in a legal order.
- Runs the fault-free simulation to produce `SIG_GOOD`.
- Builds the complete stuck-at fault list with both `SA0` and `SA1` faults.
- Runs packed fault simulation in groups of up to 64 faults at a time.
- Computes fault coverage, output-affecting faults, and aliasing information.
- Writes detailed and summary reports to the `DATA/Outputs/` directory.

### `SCR/fault_work.cpp`

This file contains the logic of the TPG, ORA, good-circuit simulation, gate evaluation, and packed fault simulation.

## 3. Internal Data Structures

The simulator uses a few simple structures to represent the circuit and results.

### `Node`

Each circuit node stores:

- `id`: node number from the benchmark
- `type`: gate type such as `and`, `or`, `nand`, `xor`, `not`, or `inpt`
- `input_ids`: ids read from JSON
- `inputs`: actual pointers to predecessor nodes
- `level`: topological evaluation level
- `val`: logic value used during simulation

For fault-free simulation, `val` behaves like a single logic bit. For packed fault simulation, `val` behaves like a 64-bit word, where each bit position represents a different fault lane.

### `Fault`

Each fault stores:

- the affected node id
- the stuck-at type (`0` or `1`)

### `RunResult`

This structure stores:

- the final good ORA signature
- the scan-in bits for each pattern
- the output bits for each pattern
- the intermediate ORA states for each pattern

### `FaultPackResult`

This stores the packed simulation outputs for one batch of faults:

- one ORA signature per simulated fault
- one flag showing whether that fault changed any primary output

## 4. Input Processing

The program first reads each JSON benchmark file and creates a `Node` object for every entry. After that, it connects nodes using their input ids. Primary inputs are identified by the type `inpt`. Primary outputs are identified structurally as nodes that do not drive any other node.

The inputs and outputs are then sorted to match the project requirements:

- Primary inputs are scanned in from lowest node id to highest node id.
- Primary outputs are scanned out from highest node id to lowest node id.

This ordering is important because both the generated test patterns and the ORA signature depend on bit order.

## 5. Levelization

To simulate the circuit correctly, the program builds a levelized representation of the graph. A node is assigned to a level only after all of its fan-in nodes already have levels. This guarantees that when a gate is evaluated, all required input values are already available.

Levelization is used in both the fault-free and faulty simulations.

## 6. Test Pattern Generator

The TPG is implemented as a 32-bit linear feedback shift register. Its seed is:

`10101010101010101010101010101010`

In hexadecimal, this is `0xAAAAAAAA`.

The feedback is computed from taps at bits 31, 21, 1, and 0. For each requested scan-in bit:

1. The current output bit is taken from bit 31.
2. The feedback bit is computed by XORing the tapped bits.
3. The register is shifted left by one position.
4. The feedback bit is inserted at the least significant position.

The program resets the TPG before the good-circuit simulation and again before each packed-fault batch so that every simulation uses the same 100 test patterns.

## 7. Output Response Analyzer

The ORA is implemented as a 16-bit signature register with initial value `0x0000`.

For each primary output bit:

1. The current output bit is shifted into the ORA.
2. A feedback bit is computed from ORA taps 15, 14, 12, and 3, together with the incoming response bit.
3. The register is shifted and updated.

After all 100 patterns have been applied, the final ORA contents become the fault-free signature `SIG_GOOD`.

This signature is later compared against faulty signatures to determine whether a fault is detected.

## 8. Fault-Free Simulation Flow

The fault-free simulation is handled by `run_good_patterns(...)`.

For each of the 100 patterns, the program:

1. Generates one bit per primary input from the TPG.
2. Assigns those bits to the PI nodes.
3. Evaluates every internal node level by level.
4. Reads the primary outputs in scan-out order.
5. Shifts each output bit into the ORA.
6. Stores the output vector for later comparison against faulty runs.

The program also stores the detailed pattern trace:

- scan-in bits
- output bits
- ORA state after each scanned-out bit

These traces are written into the legacy trace files in `DATA/Outputs/legacy traces/`.

## 9. Stuck-At Fault List

The simulator creates a complete single stuck-at fault list by assigning two faults to every node:

- stuck-at-0
- stuck-at-1

Therefore, if a circuit has `N` nodes, the full fault list contains `2N` faults.

The generated fault lists are written to `DATA/Outputs/fault lists/`.

## 10. Packed Fault Simulation

The program uses packed parallel fault simulation to improve efficiency. Instead of simulating one fault at a time, it simulates up to 64 faults together using the bits of an unsigned 64-bit word.

The method works as follows:

1. Up to 64 faults are grouped into one batch.
2. One bit position in every 64-bit word corresponds to one fault lane.
3. Two mask arrays are created:
   `sa0_masks[node_id]` forces selected lanes of a node to logic 0.
   `sa1_masks[node_id]` forces selected lanes of a node to logic 1.
4. During simulation, each node carries a 64-bit value, so 64 faulty circuits are evaluated in parallel.
5. The outputs of each pattern are compared against the stored good outputs.
6. The packed ORA state is updated for every lane.
7. At the end of the batch, each lane is unpacked into one 16-bit faulty signature.

This approach greatly reduces runtime compared to simulating every fault independently.

## 11. Detection and Aliasing

A fault is considered detected if its faulty ORA signature is different from `SIG_GOOD`.

The program also tracks whether a fault actually changed any primary output. This is important because some faults may never affect the outputs at all, while others affect outputs but still compress to the same final signature.

The reported metrics are:

- `total_faults`: total number of single stuck-at faults
- `detected_faults`: faults with faulty signature different from `SIG_GOOD`
- `coverage`: `detected_faults / total_faults`
- `output_affecting_faults`: faults that changed at least one primary output
- `aliased_faults`: output-affecting faults whose faulty ORA signature still matched `SIG_GOOD`
- `P(alias) theory`: theoretical alias probability of a 16-bit signature register, equal to `1 / 65536`
- `P(alias) observed`: observed alias rate among output-affecting faults

## 12. Generated Outputs

The program writes several output files.

### `DATA/Outputs/bist_results.txt`

This is the detailed console-style report for all circuits. It includes configuration details, fault statistics, and full pattern traces.

### `DATA/Outputs/legacy traces/*.txt`

These files store per-circuit detailed traces, including:

- scan-in bits for each pattern
- primary output bits for each pattern
- ORA signature evolution during scan-out

### `DATA/Outputs/fault lists/*.txt`

These files list every generated `SA0` and `SA1` fault for each circuit.

### `DATA/Outputs/final_report.txt`

This is the short summary report that contains the final result table for all benchmark circuits.

## 13. Final Results

The current project outputs the following summary table:

| Circuit | Faults | Detected | Coverage | Good ORA Signature |
|---|---:|---:|---:|---|
| c17 | 34 | 34 | 100.0000% | `0x405D` |
| c432 | 864 | 786 | 90.9722% | `0xBDF7` |
| c499 | 998 | 880 | 88.1764% | `0xFEC0` |
| c880 | 1760 | 1552 | 88.1818% | `0x73C3` |
| c1355 | 2710 | 2357 | 86.9742% | `0xFEC0` |

The theoretical alias probability for the 16-bit ORA is:

`1 / 65536 = 1.525879 x 10^-5`

In the current generated outputs, the observed alias count is zero for the shown benchmark runs.

## 14. Design Choices

Several design choices were made to keep the project clear and efficient.

- JSON was used as an intermediate circuit representation because it is easier to parse than raw `.isc` files in C++.
- Levelization guarantees correct combinational evaluation order.
- The same TPG seed is reused for all fault batches so that the good and faulty simulations remain directly comparable.
- Packed 64-bit simulation improves performance while keeping the implementation understandable.
- Detailed trace files are preserved to help explain how patterns and signatures evolve over time.

## 15. Limitations

This implementation focuses on combinational benchmark circuits and full single stuck-at fault simulation. It does not include:

- sequential scan chain modeling beyond the BIST-style pattern application
- fault collapsing
- timing delay fault models
- multi-valued logic such as `X` or `Z`

In addition, primary outputs are inferred structurally by checking whether a node drives any other node, which is appropriate for the benchmark format used here.

## 16. Conclusion

This project successfully implements a complete BIST-based testing flow for standard benchmark circuits. The program converts the input netlists, generates pseudorandom patterns, computes a good ORA signature, simulates full single stuck-at fault sets with packed parallelism, and reports fault coverage and aliasing statistics.

The final output files demonstrate both the detailed internal behavior of the test process and the final summary results required for evaluation. This companion report is intended to explain the implementation clearly in case a direct code review is not available.
