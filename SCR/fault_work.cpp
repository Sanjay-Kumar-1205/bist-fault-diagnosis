// Store the current TPG and ORA register states.
unsigned int tpg_reg = 0;
unsigned short ora_reg = 0;

// Reset the test pattern generator to its seed value.
void reset_tpg() {
    tpg_reg = 0xAAAAAAAA;
}

// Generate the next pseudorandom scan-in bit from the TPG.
int get_tpg_bit() {
    // Read the tapped bits and advance the 32-bit TPG by one shift.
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
    // Compact one scanned-out response bit into the 16-bit ORA.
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
    // Reset both BIST registers before starting the good-circuit run.
    reset_tpg();
    reset_ora();

    RunResult result;
    result.sig = 0;

    for (int p = 0; p < PATTERN_COUNT; p++) {
        // Start tracking one complete good-circuit pattern.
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

        // Save the captured output vector for later fault comparison.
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
    // Prepare one packed batch of faults for parallel simulation.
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

    // Restart the TPG so every packed batch sees the same 100 patterns.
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

        // Compare packed faulty outputs against the stored good outputs.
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
        // Rebuild one 16-bit signature from the packed ORA bits in this lane.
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
