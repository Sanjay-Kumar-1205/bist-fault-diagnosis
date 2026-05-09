# ECE_PROJECT_3_TESTING_AND_DIAHNOSIS

```text
project 3/
├── .git/
├── .gitattributes
├── README.md
├── DATA/
│   ├── Inputs/
│   │   ├── c17.isc
│   │   ├── c432.isc
│   │   ├── c499.isc
│   │   ├── c880.isc
│   │   └── c1355.isc
│   └── Outputs/
│       ├── json outputs/
│       │   ├── c17.json
│       │   ├── c432.json
│       │   ├── c499.json
│       │   ├── c880.json
│       │   └── c1355.json
│       ├── fault lists/
│       │   ├── c17_faults.txt
│       │   ├── c432_faults.txt
│       │   ├── c499_faults.txt
│       │   ├── c880_faults.txt
│       │   └── c1355_faults.txt
│       ├── legacy traces/
│       └── final_report.txt
└── SCR/
    ├── BIST.cpp
    ├── fault_work.cpp
    ├── converter.py
    ├── json.hpp
    └── BIST.exe

```

## 1. Converting isc files file name: `converter.py`

1. Created a file path and wrote Python code to read the `.isc` file.
2. Skipped unwanted lines and made sure that only the required data is processed.
3. Removed extra spaces from the `.isc` file for easier handling.
4. Used the `.split()` method to divide each line into useful parts.
5. Stored the extracted values in a Python dictionary so each item can be accessed separately.
6. Finally, saved the dictionaries as `.json` files in a separate folder.

## 2. Main BIST program file name: `BIST.cpp`

1. Created the main C++ file to run the BIST simulation for all benchmark circuits.
2. Made a list of the circuit file names like `c17.json`, `c432.json`, `c499.json`, `c880.json`, and `c1355.json`.
3. Read each JSON file one by one and created nodes for the circuit.
4. Connected the nodes using their input IDs so the circuit structure is built correctly.
5. Found the primary inputs and primary outputs from the circuit data.
6. Sorted the primary inputs from lowest ID to highest ID and sorted the primary outputs from highest ID to lowest ID.
7. Created levels for the nodes so the circuit can be evaluated in the correct order.
8. Called the good-circuit simulation function to get the final good signature.
9. Created the stuck-at fault list with both `SA0` and `SA1` faults.
10. Called the packed fault simulation function and printed the final fault coverage and aliasing results.

### Full code of `BIST.cpp`

```cpp
#include <iostream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <filesystem>
#include "json.hpp"

using namespace std;
using json = nlohmann::json;
namespace fs = std::filesystem;

// Store one circuit node and its connections.
struct Node {
    int id;
    string type;
    vector<int> input_ids;
    vector<Node*> inputs;
    int level;
    unsigned long long val;
};

// Store one stuck-at fault definition.
struct Fault {
    int node_id;
    int stuck_type;
};

// Store fault-free simulation outputs and debug traces.
struct RunResult {
    unsigned short sig;
    vector<vector<int> > scan_in_bits;
    vector<vector<int> > output_bits;
    vector<vector<unsigned short> > ora_steps;
};

// Store packed fault simulation results for one batch.
struct FaultPackResult {
    vector<unsigned short> sigs;
    vector<int> output_changed;
};

// Define the main simulation constants.
const int PATTERN_COUNT = 100;
const int WORD_SIZE = 64;
const double THEORETICAL_ALIAS = 1.0 / 65536.0;

// Declare the helper functions implemented in fault_work.cpp.
RunResult run_good_patterns(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*> >& levels,
                            bool store_debug);

FaultPackResult run_fault_pack(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*> >& levels,
                               vector<Fault>& faults, int start_index, int pack_size,
                               vector<vector<int> >& good_outputs);

#include "fault_work.cpp"

int main() {
    // List of benchmark circuit files to process.
    string files[5];
    files[0] = "c17.json";
    files[1] = "c432.json";
    files[2] = "c499.json";
    files[3] = "c880.json";
    files[4] = "c1355.json";

    cout << "BIST configuration" << endl;
    cout << "  TPG seed: 10101010101010101010101010101010" << endl;
    cout << "  ORA seed: 0000000000000000" << endl;
    cout << "  Scan-in order: lowest PI id -> highest PI id" << endl;
    cout << "  Scan-out order: highest PO id -> lowest PO id" << endl;
    cout << "  Patterns applied: " << PATTERN_COUNT << endl;
    cout << "-------------------" << endl;

    // Process each benchmark circuit file one by one.
    for (int file_no = 0; file_no < 5; file_no++) {
        string filename = files[file_no];
        string path = "Outputs/json outputs/" + filename;
        if (!fs::exists(path)) {
            path = "../Outputs/json outputs/" + filename;
        }

        ifstream f(path);
        if (!f.is_open()) {
            cout << "could not open " << path << endl;
            continue;
        }

        json data;
        f >> data;
        f.close();

        // Create containers for all nodes, primary inputs, and primary outputs.
        map<int, Node*> nodes;
        vector<Node*> pi;
        vector<Node*> po;

        // Build node objects from the JSON circuit description.
        for (int i = 0; i < (int)data.size(); i++) {
            Node* n = new Node();
            n->id = data[i]["id"];
            n->type = data[i]["type"];
            n->level = -1;
            n->val = 0;

            if (data[i].contains("inputs")) {
                for (int j = 0; j < (int)data[i]["inputs"].size(); j++) {
                    n->input_ids.push_back(data[i]["inputs"][j]);
                }
            }

            nodes[n->id] = n;
        }

        // Link node pointers and collect primary input nodes.
        for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
            Node* n = it->second;
            for (int i = 0; i < (int)n->input_ids.size(); i++) {
                n->inputs.push_back(nodes[n->input_ids[i]]);
            }
            if (n->type == "inpt") {
                pi.push_back(n);
            }
        }

        // Identify primary outputs as nodes that drive no other node.
        for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
            Node* n = it->second;
            bool is_output = true;

            for (map<int, Node*>::iterator it2 = nodes.begin(); it2 != nodes.end(); it2++) {
                Node* n2 = it2->second;
                for (int i = 0; i < (int)n2->inputs.size(); i++) {
                    if (n2->inputs[i]->id == n->id) {
                        is_output = false;
                    }
                }
            }

            if (is_output) {
                po.push_back(n);
            }
        }

        sort(pi.begin(), pi.end(), [](Node* a, Node* b) {
            return a->id < b->id;
        });

        sort(po.begin(), po.end(), [](Node* a, Node* b) {
            return a->id > b->id;
        });

        // Build levelized order so the circuit can be evaluated pattern by pattern.
        vector<vector<Node*> > levels;
        int done = 0;

        while (done < (int)nodes.size()) {
            vector<Node*> one_level;

            for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
                Node* n = it->second;

                if (n->level != -1) {
                    continue;
                }

                bool ready = true;
                for (int i = 0; i < (int)n->inputs.size(); i++) {
                    if (n->inputs[i]->level == -1) {
                        ready = false;
                    }
                }

                if (ready) {
                    n->level = (int)levels.size();
                    one_level.push_back(n);
                    done++;
                }
            }

            levels.push_back(one_level);
        }

        bool store_debug = (filename == "c17.json");

        // Run the fault-free circuit once to get SIG_GOOD and store good outputs.
        RunResult good_run = run_good_patterns(pi, po, levels, store_debug);
        vector<vector<int> > good_outputs = good_run.output_bits;

        // Build the full stuck-at fault list for this circuit.
        vector<Fault> faults;
        for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
            Fault f0;
            f0.node_id = it->first;
            f0.stuck_type = 0;
            faults.push_back(f0);

            Fault f1;
            f1.node_id = it->first;
            f1.stuck_type = 1;
            faults.push_back(f1);
        }

        int total_faults = (int)faults.size();
        int detected_faults = 0;
        int output_affecting_faults = 0;
        int aliased_faults = 0;

        // Simulate faults in packed groups so many single stuck-at faults run in parallel.
        for (int start = 0; start < total_faults; start += WORD_SIZE) {
            int pack_size = WORD_SIZE;
            if (start + pack_size > total_faults) {
                pack_size = total_faults - start;
            }

            FaultPackResult pack_result = run_fault_pack(pi, po, levels, faults, start, pack_size, good_outputs);

            for (int lane = 0; lane < pack_size; lane++) {
                if (pack_result.output_changed[lane] == 1) {
                    output_affecting_faults++;
                }

                if (pack_result.sigs[lane] != good_run.sig) {
                    detected_faults++;
                } else if (pack_result.output_changed[lane] == 1) {
                    aliased_faults++;
                }
            }
        }

        // Compute summary metrics from the simulation results.
        float coverage = 0.0f;
        if (total_faults > 0) {
            coverage = (float)detected_faults * 100.0f / (float)total_faults;
        }

        float observed_alias = 0.0f;
        if (output_affecting_faults > 0) {
            observed_alias = (float)aliased_faults / (float)output_affecting_faults;
        }

        // Print the final report for this circuit.
        cout << "Circuit: " << filename << endl;
        cout << "  Inputs: " << pi.size() << " | Outputs: " << po.size() << endl;
        cout << "  SIG_GOOD: 0x" << hex << uppercase << setw(4) << setfill('0') << good_run.sig << dec << setfill(' ') << endl;
        cout << "  Faults: " << total_faults << " | Detected: " << detected_faults << endl;
        cout << "  Coverage: " << fixed << setprecision(4) << coverage << "%" << endl;
        cout << "  Output-affecting faults: " << output_affecting_faults << endl;
        cout << "  Aliased faults: " << aliased_faults << endl;
        cout << "  P(alias) theory: " << scientific << setprecision(6) << THEORETICAL_ALIAS << endl;
        cout << "  P(alias) observed: " << observed_alias << endl;
        cout << defaultfloat;

        // Print extra debug traces for the c17 benchmark only.
        if (filename == "c17.json") {
            cout << "  Debug first 2 patterns:" << endl;
            for (int p = 0; p < 2 && p < (int)good_run.scan_in_bits.size(); p++) {
                cout << "    Pattern " << (p + 1) << " scan-in: ";
                for (int i = 0; i < (int)good_run.scan_in_bits[p].size(); i++) {
                    cout << good_run.scan_in_bits[p][i];
                }
                cout << endl;

                cout << "    Pattern " << (p + 1) << " outputs: ";
                for (int i = 0; i < (int)good_run.output_bits[p].size(); i++) {
                    cout << good_run.output_bits[p][i];
                }
                cout << endl;

                cout << "    Pattern " << (p + 1) << " ORA after each output bit: ";
                for (int i = 0; i < (int)good_run.ora_steps[p].size(); i++) {
                    cout << "0x" << hex << uppercase << setw(4) << setfill('0') << good_run.ora_steps[p][i] << dec << setfill(' ');
                    if (i + 1 < (int)good_run.ora_steps[p].size()) {
                        cout << " ";
                    }
                }
                cout << endl;
            }
        }

        cout << "-------------------" << endl;

        // Free all dynamically allocated node objects.
        for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
            delete it->second;
        }
    }

    return 0;
}
```

## 3. Fault simulation and ORA file name: `fault_work.cpp`

1. Created global registers for the TPG and ORA.
2. Wrote a function to reset the TPG with the seed value `1010...1010`.
3. Wrote another function to generate the next TPG bit using the given feedback polynomial.
4. Wrote a function to reset the ORA to all zeros.
5. Used the ORA update function to shift one output bit at a time into the signature register.
6. Wrote code to evaluate the good circuit gate by gate.
7. Wrote separate code to evaluate the faulty circuit while forcing stuck-at faults.
8. Ran the good circuit for 100 patterns and stored the output bits.
9. Ran packed fault simulation for multiple faults together to save time.
10. Updated the ORA serially for every shifted output bit so the final signature matches the required scan order.

### Full code of `fault_work.cpp`

```cpp
// Store the current TPG and ORA register states.
unsigned int tpg_reg = 0;
unsigned short ora_reg = 0;

// Reset the test pattern generator to its seed value.
void reset_tpg() {
    tpg_reg = 0xAAAAAAAA;
}

// Generate the next pseudorandom scan-in bit from the TPG.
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

// Reset the output response analyzer to its initial state.
void reset_ora() {
    ora_reg = 0;
}

// Shift one output bit into the ORA signature register.
void update_ora(int bit) {
    int r15 = (ora_reg >> 15) & 1;
    int r14 = (ora_reg >> 14) & 1;
    int r12 = (ora_reg >> 12) & 1;
    int r3 = (ora_reg >> 3) & 1;
    int feedback = r15 ^ r14 ^ r12 ^ r3 ^ bit;
    ora_reg = (ora_reg << 1) | feedback;
}

// Evaluate one gate in the fault-free circuit.
unsigned long long solve_gate_good(Node* n) {
    if (n->type == "inpt") {
        return n->val;
    }

    if (n->type == "and") {
        unsigned long long ans = ~0ULL;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans & n->inputs[i]->val;
        }
        return ans;
    }

    if (n->type == "nand") {
        unsigned long long ans = ~0ULL;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans & n->inputs[i]->val;
        }
        return ~ans;
    }

    if (n->type == "or") {
        unsigned long long ans = 0;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans | n->inputs[i]->val;
        }
        return ans;
    }

    if (n->type == "nor") {
        unsigned long long ans = 0;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans | n->inputs[i]->val;
        }
        return ~ans;
    }

    if (n->type == "xor") {
        unsigned long long ans = 0;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans ^ n->inputs[i]->val;
        }
        return ans;
    }

    if (n->type == "not") {
        return ~(n->inputs[0]->val);
    }

    if (n->type == "buf" || n->type == "buff" || n->type == "from") {
        return n->inputs[0]->val;
    }

    return 0;
}

// Evaluate one gate while forcing any active stuck-at faults.
unsigned long long solve_gate_faulty(Node* n, vector<unsigned long long>& sa0_masks,
                                     vector<unsigned long long>& sa1_masks) {
    unsigned long long ans = 0;

    if (n->type == "inpt") {
        ans = n->val;
    } else if (n->type == "and") {
        ans = ~0ULL;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans & n->inputs[i]->val;
        }
    } else if (n->type == "nand") {
        ans = ~0ULL;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans & n->inputs[i]->val;
        }
        ans = ~ans;
    } else if (n->type == "or") {
        ans = 0;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans | n->inputs[i]->val;
        }
    } else if (n->type == "nor") {
        ans = 0;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans | n->inputs[i]->val;
        }
        ans = ~ans;
    } else if (n->type == "xor") {
        ans = 0;
        for (int i = 0; i < (int)n->inputs.size(); i++) {
            ans = ans ^ n->inputs[i]->val;
        }
    } else if (n->type == "not") {
        ans = ~(n->inputs[0]->val);
    } else if (n->type == "buf" || n->type == "buff" || n->type == "from") {
        ans = n->inputs[0]->val;
    }

    int node_id = n->id;
    ans = ans & (~sa0_masks[node_id]);
    ans = ans | sa1_masks[node_id];
    return ans;
}

// Simulate the fault-free circuit across all BIST patterns.
RunResult run_good_patterns(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*> >& levels,
                            bool store_debug) {
    reset_tpg();
    reset_ora();

    RunResult result;
    result.sig = 0;

    for (int p = 0; p < PATTERN_COUNT; p++) {
        vector<int> one_scan_in;
        vector<int> one_output;
        vector<unsigned short> one_ora;

        // Load one generated test pattern into the primary inputs.
        for (int i = 0; i < (int)pi.size(); i++) {
            int bit = get_tpg_bit();
            pi[i]->val = bit;
            if (store_debug) {
                one_scan_in.push_back(bit);
            }
        }

        // Evaluate the fault-free circuit for the current pattern.
        for (int i = 0; i < (int)levels.size(); i++) {
            for (int j = 0; j < (int)levels[i].size(); j++) {
                Node* n = levels[i][j];
                if (n->type != "inpt") {
                    n->val = solve_gate_good(n);
                }
            }
        }

        // `po` is pre-sorted as highest id -> lowest id in ans.cpp, so
        // iterating forward here already matches the required scan-out order.
        for (int i = 0; i < (int)po.size(); i++) {
            int bit = (int)(po[i]->val & 1ULL);
            one_output.push_back(bit);
            update_ora(bit);
            if (store_debug) {
                one_ora.push_back(ora_reg);
            }
        }

        result.output_bits.push_back(one_output);

        if (store_debug) {
            result.scan_in_bits.push_back(one_scan_in);
            result.ora_steps.push_back(one_ora);
        }
    }

    result.sig = ora_reg;
    return result;
}

// Simulate packed single stuck-at faults across sequential BIST patterns while preserving ORA order.
FaultPackResult run_fault_pack(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*> >& levels,
                               vector<Fault>& faults, int start_index, int pack_size,
                               vector<vector<int> >& good_outputs) {
    // Find the largest node id so the fault mask arrays can be sized safely.
    int max_id = 0;
    for (int i = 0; i < (int)levels.size(); i++) {
        for (int j = 0; j < (int)levels[i].size(); j++) {
            if (levels[i][j]->id > max_id) {
                max_id = levels[i][j]->id;
            }
        }
    }

    // Build bit masks that inject one packed fault into each word lane.
    vector<unsigned long long> sa0_masks(max_id + 1, 0ULL);
    vector<unsigned long long> sa1_masks(max_id + 1, 0ULL);

    for (int lane = 0; lane < pack_size; lane++) {
        int index = start_index + lane;
        unsigned long long bit = (1ULL << lane);
        if (faults[index].stuck_type == 0) {
            sa0_masks[faults[index].node_id] |= bit;
        } else {
            sa1_masks[faults[index].node_id] |= bit;
        }
    }

    // Track the packed ORA states and whether any packed output changed.
    vector<unsigned long long> ora_bits(16, 0ULL);
    unsigned long long changed_mask = 0ULL;

    reset_tpg();

    for (int p = 0; p < PATTERN_COUNT; p++) {
        // Apply the current sequential pattern to all packed fault lanes at once.
        for (int i = 0; i < (int)pi.size(); i++) {
            int bit = get_tpg_bit();
            if (bit == 0) {
                pi[i]->val = 0ULL;
            } else {
                pi[i]->val = ~0ULL;
            }
            pi[i]->val = pi[i]->val & (~sa0_masks[pi[i]->id]);
            pi[i]->val = pi[i]->val | sa1_masks[pi[i]->id];
        }

        // Evaluate the circuit in parallel for every packed single stuck-at fault.
        for (int i = 0; i < (int)levels.size(); i++) {
            for (int j = 0; j < (int)levels[i].size(); j++) {
                Node* n = levels[i][j];
                if (n->type != "inpt") {
                    n->val = solve_gate_faulty(n, sa0_masks, sa1_masks);
                }
            }
        }

        // `po` is pre-sorted as highest id -> lowest id in ans.cpp, so
        // iterating forward here preserves the same scan-out order.
        for (int i = 0; i < (int)po.size(); i++) {
            unsigned long long out_word = po[i]->val;
            if (good_outputs[p][i] == 1) {
                changed_mask |= (~out_word);
            } else {
                changed_mask |= out_word;
            }

            unsigned long long feedback = ora_bits[15] ^ ora_bits[14] ^ ora_bits[12] ^ ora_bits[3] ^ out_word;
            for (int k = 15; k >= 1; k--) {
                ora_bits[k] = ora_bits[k - 1];
            }
            ora_bits[0] = feedback;
        }
    }

    // Convert packed ORA bits back into one signature per simulated fault.
    FaultPackResult result;
    result.sigs.resize(pack_size, 0);
    result.output_changed.resize(pack_size, 0);

    for (int lane = 0; lane < pack_size; lane++) {
        unsigned short sig = 0;
        for (int b = 0; b < 16; b++) {
            int bit = (int)((ora_bits[b] >> lane) & 1ULL);
            sig = sig | ((unsigned short)bit << b);
        }
        result.sigs[lane] = sig;
        if (((changed_mask >> lane) & 1ULL) != 0ULL) {
            result.output_changed[lane] = 1;
        }
    }

    return result;
}
```

## 4. Simple working steps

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
