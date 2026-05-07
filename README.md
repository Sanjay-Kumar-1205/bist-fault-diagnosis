# ECE_PROJECT_2_TESTING_AND_DIAHNOSIS

```text
ECE_PROJECT_2_TESTING_AND_DIAHNOSIS
|
|-- Inputs File
|   |-- c17.isc
|   |-- c432.isc
|   |-- c499.isc
|   |-- c880.isc
|   `-- c1355.isc
|
|-- Outputs
|   |-- bist_results.txt
|   `-- json outputs
|       |-- c17.json
|       |-- c432.json
|       |-- c499.json
|       |-- c880.json
|       `-- c1355.json
|
|-- SCR
|   |-- BIST.cpp
|   |-- converter.py
|   |-- fault_work.cpp
|   `-- json.hpp
|
`-- README.md
```

## Converting isc files file name: `converter.py`

Created a file path and wrote Python code to read the `.isc` file.  
Skipped unwanted lines and made sure that only the required data is processed.  
Removed extra spaces from the `.isc` file for easier handling.  
Used the `.split()` method to divide each line into useful parts.  
Stored the extracted values in a Python dictionary so each item can be accessed separately.  
Finally, saved the dictionaries as `.json` files in a separate folder.

## Main BIST program file name: `BIST.cpp`

Created the main C++ file to run the BIST simulation for all benchmark circuits.  
Made a list of the circuit file names like `c17.json`, `c432.json`, `c499.json`, `c880.json`, and `c1355.json`.  
Read each JSON file one by one and created nodes for the circuit.  
Connected the nodes using their input IDs so the circuit structure is built correctly.  
Found the primary inputs and primary outputs from the circuit data.  
Sorted the primary inputs from lowest ID to highest ID and sorted the primary outputs from highest ID to lowest ID.  
Created levels for the nodes so the circuit can be evaluated in the correct order.  
Called the good-circuit simulation function to get the final good signature.  
Created the stuck-at fault list with both `SA0` and `SA1` faults.  
Called the packed fault simulation function and printed the final fault coverage and aliasing results.

## Fault simulation and ORA file name: `fault_work.cpp`

Created global registers for the TPG and ORA.  
Wrote a function to reset the TPG with the seed value `1010...1010`.  
Wrote another function to generate the next TPG bit using the given feedback polynomial.  
Wrote a function to reset the ORA to all zeros.  
Used the ORA update function to shift one output bit at a time into the signature register.  
Wrote code to evaluate the good circuit gate by gate.  
Wrote separate code to evaluate the faulty circuit while forcing stuck-at faults.  
Ran the good circuit for 100 patterns and stored the output bits.  
Ran packed fault simulation for multiple faults together to save time.  
Updated the ORA serially for every shifted output bit so the final signature matches the required scan order.

## Simple working steps

1. Read the circuit file.
2. Build the circuit graph.
3. Find inputs and outputs.
4. Generate patterns using TPG.
5. Apply inputs to the circuit.
6. Evaluate the circuit output.
7. Shift outputs into ORA.
8. Save the good signature.
9. Simulate faults.
10. Compare faulty signature with good signature.
11. Calculate fault coverage.
12. Print the final results.

## Small code examples

TPG reset:

```cpp
void reset_tpg() {
    tpg_reg = 0xAAAAAAAA;
}
```

TPG next bit:

```cpp
int get_tpg_bit() {
    int b31 = (tpg_reg >> 31) & 1;
    int b21 = (tpg_reg >> 21) & 1;
    int b1 = (tpg_reg >> 1) & 1;
    int b0 = tpg_reg & 1;
    int feedback = b31 ^ b21 ^ b1 ^ b0;
    int out_bit = b31;
    tpg_reg = (tpg_reg << 1) | feedback;
    return out_bit;
}
```

ORA update:

```cpp
void update_ora(int bit) {
    int r15 = (ora_reg >> 15) & 1;
    int r14 = (ora_reg >> 14) & 1;
    int r12 = (ora_reg >> 12) & 1;
    int r3 = (ora_reg >> 3) & 1;
    int feedback = r15 ^ r14 ^ r12 ^ r3 ^ bit;
    ora_reg = (ora_reg << 1) | feedback;
}
```

Main settings:

```cpp
const int PATTERN_COUNT = 100;
const int WORD_SIZE = 64;
const double THEORETICAL_ALIAS = 1.0 / 65536.0;
```
