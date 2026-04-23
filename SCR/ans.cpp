#include <iostream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <fstream>
#include "json.hpp" // Ensure nlohmann/json is in your project directory

using namespace std;
using json = nlohmann::json;

// --- DATA STRUCTURES ---
struct Node {
    int id;
    string type;
    vector<int> input_ids;
    vector<Node*> inputs;
    int level = -1;
    unsigned long long val = 0; 
};

// Global Fault State
int fault_node_id = -1; 
int fault_type = -1; // 0 for SA0, 1 for SA1

// --- BIST HARDWARE MODELS ---

uint32_t tpg_reg;
void reset_tpg() { tpg_reg = 0xAAAAAAAA; }

// Fibonacci TPG: x^32 + x^22 + x^2 + x^1 + 1
int get_tpg_bit() {
    int b31 = (tpg_reg >> 31) & 1;
    int b21 = (tpg_reg >> 21) & 1; 
    int b1  = (tpg_reg >> 1) & 1;
    int b0  = (tpg_reg >> 0) & 1;
    int feedback = b31 ^ b21 ^ b1 ^ b0;
    int out_bit = b31; // Using S[31] as serial scan-in
    tpg_reg = (tpg_reg << 1) | (uint32_t)feedback;
    return out_bit;
}

uint16_t ora_reg;
void reset_ora() { ora_reg = 0; }

// Serial ORA: x^16 + x^15 + x^13 + x^4 + 1
void update_ora(int bit) {
    int r15 = (ora_reg >> 15) & 1;
    int r14 = (ora_reg >> 14) & 1;
    int r13 = (ora_reg >> 13) & 1;
    int r4  = (ora_reg >> 4) & 1;
    int feedback = r15 ^ r14 ^ r13 ^ r4 ^ bit;
    ora_reg = (ora_reg << 1) | (uint16_t)feedback;
}

// --- LOGIC EVALUATION ---

unsigned long long solve_gate(Node* n) {
    // Inject Fault
    if (n->id == fault_node_id) {
        return (fault_type == 0) ? 0ULL : ~0ULL;
    }

    if (n->type == "inpt") return n->val;
    
    unsigned long long res;
    if (n->type == "and") {
        res = ~0ULL;
        for (auto in : n->inputs) res &= in->val;
    } else if (n->type == "nand") {
        res = ~0ULL;
        for (auto in : n->inputs) res &= in->val;
        res = ~res;
    } else if (n->type == "or") {
        res = 0;
        for (auto in : n->inputs) res |= in->val;
    } else if (n->type == "nor") {
        res = 0;
        for (auto in : n->inputs) res |= in->val;
        res = ~res;
    } else if (n->type == "xor") {
        res = 0;
        for (auto in : n->inputs) res ^= in->val;
    } else if (n->type == "not") {
        res = ~(n->inputs[0]->val);
    } else if (n->type == "buf" || n->type == "from") {
        res = n->inputs[0]->val;
    } else {
        res = 0;
    }
    return res;
}

// --- SIMULATION RUNNER ---

uint16_t run_100_patterns(vector<Node*>& pi, vector<Node*>& po, vector<vector<Node*>>& levels) {
    reset_tpg();
    reset_ora();

    for (int p = 0; p < 100; p++) {
        // 1. Scan-In (nin shifts) - Low to High
        for (auto n : pi) n->val = get_tpg_bit();

        // 2. Capture (Evaluate levels)
        for (auto& lvl : levels) {
            for (Node* n : lvl) {
                if (n->type != "inpt") n->val = solve_gate(n);
            }
        }

        // 3. Scan-Out & Compact (nout shifts) - High to Low
        for (int j = po.size() - 1; j >= 0; j--) {
            update_ora(po[j]->val & 1);
        }
    }
    return ora_reg;
}

int main() {
    string circuit_files[] = {"c17.json", "c432.json", "c499.json", "c880.json", "c1355.json"};

    for (string filename : circuit_files) {
        ifstream f(filename);
        if (!f.is_open()) continue;
        json data = json::parse(f);

        map<int, Node*> nodes;
        vector<Node*> pi, po;

        // Parse JSON
        for (auto& item : data) {
            Node* n = new Node();
            n->id = item["id"];
            n->type = item["type"];
            if (item.contains("inputs")) {
                for (int in_id : item["inputs"]) n->input_ids.push_back(in_id);
            }
            nodes[n->id] = n;
        }

        // Connect pointers and identify PI/PO
        for (auto const& [id, n] : nodes) {
            for (int in_id : n->input_ids) n->inputs.push_back(nodes[in_id]);
            if (n->type == "inpt") pi.push_back(n);
        }
        for (auto const& [id, n] : nodes) {
            bool is_po = true;
            for (auto const& [id2, n2] : nodes) {
                for (auto in : n2->inputs) if (in->id == n->id) is_po = false;
            }
            if (is_po) po.push_back(n);
        }

        // SORT FOR SCAN ORDER
        sort(pi.begin(), pi.end(), [](Node* a, Node* b) { return a->id < b->id; });
        sort(po.begin(), po.end(), [](Node* a, Node* b) { return a->id > b->id; });

        // LEVELIZATION
        vector<vector<Node*>> levels;
        int count = 0;
        while (count < nodes.size()) {
            vector<Node*> lvl;
            for (auto const& [id, n] : nodes) {
                if (n->level != -1) continue;
                bool ready = true;
                for (auto in : n->inputs) if (in->level == -1) ready = false;
                if (ready) {
                    n->level = levels.size();
                    lvl.push_back(n);
                    count++;
                }
            }
            levels.push_back(lvl);
        }

        // --- EXECUTE BIST ---

        // 1. Good Signature
        fault_node_id = -1;
        uint16_t sig_good = run_100_patterns(pi, po, levels);

        // 2. Fault Simulation
        int total_f = 0, detected_f = 0;
        for (auto const& [id, n] : nodes) {
            for (int type : {0, 1}) {
                total_f++;
                fault_node_id = id;
                fault_type = type;
                if (run_100_patterns(pi, po, levels) != sig_good) detected_f++;
            }
        }

        // OUTPUT FOR YOUR TABLE
        cout << "Circuit: " << filename << endl;
        cout << "  SIG_GOOD: 0x" << hex << uppercase << sig_good << dec << endl;
        cout << "  Faults: " << total_f << " | Detected: " << detected_f << endl;
        cout << "  Coverage: " << (float)detected_f / total_f * 100 << "%" << endl;
        cout << "  P(alias): 1.5259e-05" << endl << "-------------------" << endl;

        for (auto const& [id, n] : nodes) delete n;
    }
    return 0;
}