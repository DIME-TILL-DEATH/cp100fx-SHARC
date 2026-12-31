"""An ordinary effect library must contain no writable static data."""
import subprocess
import sys
for obj in sys.argv[1:]:
    output = subprocess.check_output(["nm", "--defined-only", obj], text=True)
    for line in output.splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[1] in "BbDdCcSsGg":
            raise SystemExit(f"Writable static symbol: {obj}: {line}")
print("No writable static data in ordinary effect objects")
