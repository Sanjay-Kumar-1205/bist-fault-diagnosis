import os
import json

script_dir = os.path.dirname(os.path.abspath(__file__))
repo_dir = os.path.dirname(script_dir)

input_folder = os.path.join(repo_dir, "DATA", "Inputs")
output_folder = os.path.join(repo_dir, "DATA", "Outputs", "json outputs")

if not os.path.exists(output_folder):
    os.makedirs(output_folder)

files = os.listdir(input_folder)

for file_name in files:
    if ".isc" not in file_name.lower():
        continue

    print("doing", file_name)

    full_path = os.path.join(input_folder, file_name)
    f = open(full_path, "r")
    lines = f.readlines()
    f.close()

    gates = []
    name_to_id = {}
    i = 0

    while i < len(lines):
        line = lines[i].strip()

        if line == "":
            i = i + 1
            continue

        if line[0] == "*" or line[0] == "#":
            i = i + 1
            continue

        parts = line.split()

        if len(parts) == 0:
            i = i + 1
            continue

        if not parts[0].isdigit():
            i = i + 1
            continue

        gate_id = int(parts[0])
        gate_name = parts[1]
        gate_type = parts[2].lower()

        name_to_id[gate_name] = gate_id

        inputs = []

        if gate_type == "from":
            if len(parts) >= 4:
                source_name = parts[3]
                if source_name in name_to_id:
                    inputs.append(name_to_id[source_name])

        else:
            if len(parts) >= 5 and parts[4].isdigit():
                input_count = int(parts[4])
                if input_count > 0:
                    i = i + 1
                    next_parts = lines[i].strip().split()
                    for x in next_parts:
                        if x.isdigit():
                            inputs.append(int(x))

        one_gate = {}
        one_gate["id"] = gate_id
        one_gate["type"] = gate_type
        one_gate["inputs"] = inputs
        gates.append(one_gate)

        i = i + 1

    new_name = file_name.replace(".isc", ".json")
    out_path = os.path.join(output_folder, new_name)

    f = open(out_path, "w")
    json.dump(gates, f, indent=2)
    f.close()

    print("saved", new_name)

print("finished all")
