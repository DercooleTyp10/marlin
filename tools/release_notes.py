# Prints a release's text from CHANGELOG.md: release_notes.py v1.4.1
import os, re, sys

tag = sys.argv[1]
log = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "CHANGELOG.md"), encoding="utf-8").read()
parts = re.split(r"^## (\S+) - (\S+)\n", log, flags=re.M)[1:]
versions = [(parts[i], parts[i + 1], parts[i + 2].strip()) for i in range(0, len(parts), 3)]
at = [v[0] for v in versions].index(tag.lstrip("v"))  # fails when the version is missing: it needs an entry first

print(f"""## What's new

{versions[at][2]}

## Install

1. From the [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) zip (0.28.1 or newer), copy only `bin\\ViceHook.dll` into the `mods` folder beside `vodka.exe`. You don't need its installer or anything else in it.
2. Unzip `Marlin-{tag}-Windows-x64.zip` into the same folder.
3. In the VODKA launcher, switch on ViceHook and Marlin under **Mods**.
4. Start the story and press F4.

Back up your save first. Game version 1.0.2.1, story mode only.

## Files

| File | For |
| --- | --- |
| `Marlin-{tag}-Windows-x64.zip` | **Players.** The mod, ready to use |
| `Marlin-{tag}-Corresponding-Source.zip` | Building it yourself, with the parts of ViceHook it needs |
| `SHA256SUMS.txt` | Checking that a download is intact |
""")
if versions[at + 1:]:
    print("<details>\n<summary>Earlier versions</summary>\n")
    for number, date, text in versions[at + 1:]:
        print(f"### {number} - {date}\n\n{text}\n")
    print("</details>")
