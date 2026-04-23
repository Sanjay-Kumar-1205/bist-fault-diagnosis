import os
import json

folder_in = r"D:\project 3\project 3\ISC File"
folder_out = r"D:\project 3\project 3\Outputs\json outputs"

if not os.path.exists(folder_out):
    os.makedirs(folder_out)

for file in os.listdir(folder_in):
    if ".isc" not in file.lower():
        continue

    print("doing", file)

    path = os.path.join(folder_in, file)

    f = open(path, "r")
    lines = f.readlines()
    f.close()

    gates = []
    i = 0
    while i < len(lines):
        line = lines[i].strip()

        if line == "" or line[0] == "*" or line[0] == "#":
            i = i + 1
            continue

        words = line.split()

        if len(words) == 0 or not words[0].isdigit():
            i = i + 1
            continue

        idd = int(words[0])
        typ = words[2].lower()

        ins = []

        if typ == "from":
            for w in words:
                if "gat" in w:
                    number = w.replace("gat", "")
                    if number.isdigit():
                        ins.append(int(number))

        elif len(words) >= 5 and words[4].isdigit():
            num = int(words[4])
            if num > 0:
                i = i + 1
                nextline = lines[i].strip().split()
                for x in nextline:
                    if x.isdigit():
                        ins.append(int(x))

        gates.append({"id": idd, "type": typ, "inputs": ins})

        i = i + 1

    newfile = file.replace(".isc", ".json")
    outpath = os.path.join(folder_out, newfile)

    f = open(outpath, "w")
    json.dump(gates, f, indent=2)
    f.close()

    print("saved", newfile)

print("finished all")