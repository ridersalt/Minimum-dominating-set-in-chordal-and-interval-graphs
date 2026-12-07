import sys

path = sys.argv[1]

with open(path, "r") as file:
  lines = file.readlines()

with open(path + ".gr", "w") as out:
  for line in lines:
    if line.startswith("e "): out.write(line[2:])
    elif line.startswith("p edge "): out.write("p ds " + line[len("p edge "):])
    else: out.write(line)