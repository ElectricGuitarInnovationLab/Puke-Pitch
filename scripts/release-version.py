"""Read the project version, or update it when preparing a release."""
import os
from pathlib import Path
import re
import sys

project = Path(__file__).resolve().parents[1] / "CMakeLists.txt"
source = project.read_text()
match = re.search(r"^project\(PukePitch VERSION ([0-9.]+) LANGUAGES C CXX\)$", source, re.M)
if not match:
    sys.exit("Could not find the PukePitch project version.")

def parse(version):
    number = r"(?:0|[1-9][0-9]*)"
    if not re.fullmatch(fr"{number}\.{number}\.{number}", version):
        sys.exit("Expected MAJOR.MINOR.PATCH without leading zeros.")
    parts = tuple(map(int, version.split(".")))
    # JUCE packs the AU version into a 16:8:8 field.
    if any(value > limit for value, limit in zip(parts, (65535, 255, 255))):
        sys.exit("Maximum version components are 65535.255.255.")
    return parts

current = parse(match[1])
if len(sys.argv) == 1:
    if os.getenv("GITHUB_REF_TYPE") == "tag" and os.getenv("GITHUB_REF_NAME") != f"v{match[1]}":
        sys.exit("The release tag must match the CMake version.")
    print(match[1])
elif len(sys.argv) == 2:
    version = sys.argv[1]
    if parse(version) <= current:
        sys.exit("Expected a version higher than the current CMake project version.")
    project.write_text(source[:match.start(1)] + version + source[match.end(1):])
else:
    sys.exit("Usage: release-version.py [MAJOR.MINOR.PATCH]")
