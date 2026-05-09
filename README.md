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

struct TeeBuffer : streambuf {
    streambuf* first;
    streambuf* second;

    TeeBuffer(streambuf* a, streambuf* b) : first(a), second(b) {}

protected:
    int overflow(int c) override {
        if (c == EOF) {
            return !EOF;
        }

        const int r1 = first ? first->sputc((char)c) : c;
        const int r2 = second ? second->sputc((char)c) : c;
        return (r1 == EOF || r2 == EOF) ? EOF : c;
    }

    int sync() override {
        const int s1 = first ? first->pubsync() : 0;
        const int s2 = second ? second->pubsync() : 0;
        return (s1 == 0 && s2 == 0) ? 0 : -1;
    }
};

fs::path resolve_path(const string& repo_relative) {
    fs::path local = repo_relative;
    if (fs::exists(local)) {
        return local;
    }

    fs::path from_scr = fs::path("..") / repo_relative;
    if (fs::exists(from_scr)) {
        return from_scr;
    }

    return local;
}

struct Node {
    int id;
    string type;
    vector<int> input_ids;
    vector<Node*> inputs;
    int level;
    unsigned long long val;
};

struct Fault {
    int node_id;
    int stuck_type;
};

struct RunResult {
    unsigned short sig;
    vector<vector<int> > scan_in_bits;
    vector<vector<int> > output_bits;
    vector<vector<unsigned short> > ora_steps;
};

struct FaultPackResult {
    vector<unsigned short> sigs;
    vector<int> output_changed;
};

struct CircuitSummary {
    string name;
    int total_faults;
    int detected_faults;
    float coverage;
    unsigned short good_sig;
};

const int PATTERN_COUNT = 100;
const int WORD_SIZE = 64;
const double THEORETICAL_ALIAS = 1.0 / 65536.0;

RunResult run_good_patterns(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*> >& levels,
                            bool store_debug);

FaultPackResult run_fault_pack(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*> >& levels,
                               vector<Fault>& faults, int start_index, int pack_size,
                               vector<vector<int> >& good_outputs);

#include "fault_work.cpp"

int main() {
    fs::path outputs_dir = resolve_path("DATA/Outputs");
    fs::path json_outputs_dir = outputs_dir / "json outputs";
    fs::create_directories(outputs_dir);
    fs::create_directories(json_outputs_dir);
    fs::create_directories(outputs_dir / "fault lists");
    fs::create_directories(outputs_dir / "legacy traces");

    ofstream detailed_report(outputs_dir / "bist_results.txt");
    TeeBuffer tee_buffer(cout.rdbuf(), detailed_report.rdbuf());
    cout.rdbuf(&tee_buffer);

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

    vector<CircuitSummary> summaries;

    for (int file_no = 0; file_no < 5; file_no++) {
        string filename = files[file_no];
        fs::path path = json_outputs_dir / filename;

        ifstream f(path);
        if (!f.is_open()) {
            cout << "could not open " << path << endl;
            cout << "run converter.py first to regenerate missing JSON files in DATA/Outputs/json outputs" << endl;
            continue;
        }

        json data;
        f >> data;
        f.close();

        map<int, Node*> nodes;
        vector<Node*> pi;
        vector<Node*> po;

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

        for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
            Node* n = it->second;
            for (int i = 0; i < (int)n->input_ids.size(); i++) {
                n->inputs.push_back(nodes[n->input_ids[i]]);
            }
            if (n->type == "inpt") {
                pi.push_back(n);
            }
        }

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

        bool store_debug = true;

        RunResult good_run = run_good_patterns(pi, po, levels, store_debug);
        vector<vector<int> > good_outputs = good_run.output_bits;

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

        fs::path fault_dir = outputs_dir / "fault lists";
        string circuit_name = filename.substr(0, filename.find(".json"));
        fs::path fault_path = fault_dir / (circuit_name + "_faults.txt");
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

        float coverage = 0.0f;
        if (total_faults > 0) {
            coverage = (float)detected_faults * 100.0f / (float)total_faults;
        }

        float observed_alias = 0.0f;
        if (output_affecting_faults > 0) {
            observed_alias = (float)aliased_faults / (float)output_affecting_faults;
        }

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

        fs::path legacy_trace_path = outputs_dir / "legacy traces" / (circuit_name + "_legacy_output.txt");
        ofstream legacy_trace_file(legacy_trace_path);
        if (legacy_trace_file.is_open()) {
            legacy_trace_file << "Circuit: " << filename << endl;
            legacy_trace_file << "  Inputs: " << pi.size() << " | Outputs: " << po.size() << endl;
            legacy_trace_file << "  SIG_GOOD: 0x" << hex << uppercase << setw(4) << setfill('0') << good_run.sig
                              << dec << setfill(' ') << endl;
            legacy_trace_file << "  Faults: " << total_faults << " | Detected: " << detected_faults << endl;
            legacy_trace_file << "  Coverage: " << fixed << setprecision(4) << coverage << "%" << endl;
            legacy_trace_file << "  Output-affecting faults: " << output_affecting_faults << endl;
            legacy_trace_file << "  Aliased faults: " << aliased_faults << endl;
            legacy_trace_file << "  P(alias) theory: " << scientific << setprecision(6) << THEORETICAL_ALIAS << endl;
            legacy_trace_file << "  P(alias) observed: " << observed_alias << endl;
            legacy_trace_file << defaultfloat;
            legacy_trace_file << "  Pattern traces (all 100 patterns):" << endl;

            for (int p = 0; p < (int)good_run.scan_in_bits.size(); p++) {
                legacy_trace_file << "    Pattern " << setw(3) << setfill('0') << (p + 1) << dec << setfill(' ') << endl;

                legacy_trace_file << "      Scan-in : ";
                for (int i = 0; i < (int)good_run.scan_in_bits[p].size(); i++) {
                    legacy_trace_file << good_run.scan_in_bits[p][i];
                }
                legacy_trace_file << endl;

                legacy_trace_file << "      Outputs : ";
                for (int i = 0; i < (int)good_run.output_bits[p].size(); i++) {
                    legacy_trace_file << good_run.output_bits[p][i];
                }
                legacy_trace_file << endl;

                legacy_trace_file << "      ORA     : ";
                for (int i = 0; i < (int)good_run.ora_steps[p].size(); i++) {
                    legacy_trace_file << "0x" << hex << uppercase << setw(4) << setfill('0') << good_run.ora_steps[p][i]
                                      << dec << setfill(' ');
                    if (i + 1 < (int)good_run.ora_steps[p].size()) {
                        legacy_trace_file << " -> ";
                    }
                }
                legacy_trace_file << endl;

                if (p + 1 < (int)good_run.scan_in_bits.size()) {
                    legacy_trace_file << "      ----------------------------------------" << endl;
                }
            }
            legacy_trace_file << "-------------------" << endl;
        }

        CircuitSummary summary;
        summary.name = circuit_name;
        summary.total_faults = total_faults;
        summary.detected_faults = detected_faults;
        summary.coverage = coverage;
        summary.good_sig = good_run.sig;
        summaries.push_back(summary);

        for (map<int, Node*>::iterator it = nodes.begin(); it != nodes.end(); it++) {
            delete it->second;
        }
    }

    cout << "+---------+---------+-----------+-----------+--------------------+" << endl;
    cout << "| Circuit | #Faults | #Detected | Coverage  | Good ORA Signature |" << endl;
    cout << "+---------+---------+-----------+-----------+--------------------+" << endl;
    for (int i = 0; i < (int)summaries.size(); i++) {
        cout << "| " << left << setw(7) << summaries[i].name
             << " | " << right << setw(7) << summaries[i].total_faults
             << " | " << setw(9) << summaries[i].detected_faults
             << " | " << setw(8) << fixed << setprecision(4) << summaries[i].coverage << "%"
             << " | 0x" << hex << uppercase << setw(4) << setfill('0') << summaries[i].good_sig
             << dec << setfill(' ') << "             |" << endl;
    }
    cout << "+---------+---------+-----------+-----------+--------------------+" << endl;
    cout << "P(alias) theory for all circuits: 1 / 65536 ~= "
         << scientific << setprecision(6) << THEORETICAL_ALIAS << endl;
    cout << defaultfloat;

    fs::path report_path = outputs_dir / "final_report.txt";
    ofstream report_file(report_path);
    if (report_file.is_open()) {
        report_file << "-------------------" << endl;
        report_file << "+---------+---------+-----------+-----------+--------------------+" << endl;
        report_file << "| Circuit | #Faults | #Detected | Coverage  | Good ORA Signature |" << endl;
        report_file << "+---------+---------+-----------+-----------+--------------------+" << endl;
        for (int i = 0; i < (int)summaries.size(); i++) {
            report_file << "| " << left << setw(7) << summaries[i].name
                        << " | " << right << setw(7) << summaries[i].total_faults
                        << " | " << setw(9) << summaries[i].detected_faults
                        << " | " << setw(8) << fixed << setprecision(4) << summaries[i].coverage << "%"
                        << " | 0x" << hex << uppercase << setw(4) << setfill('0') << summaries[i].good_sig
                        << dec << setfill(' ') << "             |" << endl;
        }
        report_file << "+---------+---------+-----------+-----------+--------------------+" << endl;
        report_file << "P(alias) theory for all circuits: 1 / 65536 ~= "
                    << scientific << setprecision(6) << THEORETICAL_ALIAS << endl;
        report_file << defaultfloat;
        report_file << "-------------------" << endl;
        report_file << "This table is the short summary add-on." << endl;
        report_file << "The full step-by-step pattern behavior is still shown in the main run output." << endl;
        report_file.close();
    }

    cout.rdbuf(tee_buffer.first);
    return 0;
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
