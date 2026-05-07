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
        // Choose the current circuit JSON file for this simulation run.
        string filename = files[file_no];
        string path = "Outputs/json outputs/" + filename;
        if (!fs::exists(path)) {
            path = "../Outputs/json outputs/" + filename;
        }

        // Open the circuit netlist file before building the graph.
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

        // Sort inputs and outputs to match the required scan order.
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

            // Save one ready-to-evaluate level of the circuit graph.
            levels.push_back(one_level);
        }

        bool store_debug = true;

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

        // Write a separate text file showing how the fault list was created.
        string fault_dir = "Outputs/fault lists";
        if (!fs::exists(fault_dir)) {
            fs::create_directories(fault_dir);
        }

        string fault_path = fault_dir + "/" + filename.substr(0, filename.find(".json")) + "_faults.txt";
        ofstream fault_file(fault_path);
        if (fault_file.is_open()) {
            fault_file << "Fault list for " << filename << endl;
            fault_file << "Total faults: " << faults.size() << endl;
            fault_file << "-------------------" << endl;

            for (int i = 0; i < (int)faults.size(); i++) {
                fault_file << "Fault " << setw(4) << setfill('0') << (i + 1) << dec << setfill(' ')
                           << " : Node " << faults[i].node_id
                           << " SA" << faults[i].stuck_type << endl;
            }

            fault_file.close();
        }

        int total_faults = (int)faults.size();
        int detected_faults = 0;
        int output_affecting_faults = 0;
        int aliased_faults = 0;

        // Simulate faults in packed groups so many single stuck-at faults run in parallel.
        for (int start = 0; start < total_faults; start += WORD_SIZE) {
            // Choose one packed batch of faults for parallel simulation.
            int pack_size = WORD_SIZE;
            if (start + pack_size > total_faults) {
                pack_size = total_faults - start;
            }

            FaultPackResult pack_result = run_fault_pack(pi, po, levels, faults, start, pack_size, good_outputs);

            for (int lane = 0; lane < pack_size; lane++) {
                // Mark faults whose effect reaches at least one primary output.
                if (pack_result.output_changed[lane] == 1) {
                    output_affecting_faults++;
                }

                // Detect faults by comparing the faulty signature with the good signature.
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

        // Print every stored pattern trace for this circuit.
        cout << "  Pattern traces (all 100 patterns):" << endl;
        for (int p = 0; p < (int)good_run.scan_in_bits.size(); p++) {
            cout << "    Pattern " << setw(3) << setfill('0') << (p + 1) << dec << setfill(' ') << endl;

            cout << "      Scan-in : ";
            for (int i = 0; i < (int)good_run.scan_in_bits[p].size(); i++) {
                cout << good_run.scan_in_bits[p][i];
            }
            cout << endl;

            cout << "      Outputs : ";
            for (int i = 0; i < (int)good_run.output_bits[p].size(); i++) {
                cout << good_run.output_bits[p][i];
            }
            cout << endl;

            cout << "      ORA     : ";
            for (int i = 0; i < (int)good_run.ora_steps[p].size(); i++) {
                cout << "0x" << hex << uppercase << setw(4) << setfill('0') << good_run.ora_steps[p][i] << dec << setfill(' ');
                if (i + 1 < (int)good_run.ora_steps[p].size()) {
                    cout << " -> ";
                }
            }
            cout << endl;

            if (p + 1 < (int)good_run.scan_in_bits.size()) {
                cout << "      ----------------------------------------" << endl;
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
