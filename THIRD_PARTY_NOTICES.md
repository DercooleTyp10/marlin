# Third-party material

Marlin's own code is MIT ([LICENSE](LICENSE)). It builds on the work below. Ship this file, or `package/README.txt`, wherever you ship `Marlin.asi`.

## ViceHook and ViceMenu (MIT)

https://github.com/0x000NULL/vicehook, Copyright (c) 2026 Ethan Aldrich.
The script hook Marlin runs on. Marlin is built with its SDK and some of ViceMenu's lists, and drives the game the way ViceMenu does. None of its source is in this repository.

ViceHook's `natives.h` is adapted from the GTA VI NativeDB of ScriptHook VI (`modpapi/scripthook-vi`), licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

## Kerosene (MIT)

https://github.com/ACDevkit/Kerosene, Copyright (c) 2026 ACDevkit and the Kerosene contributors (https://kerosene.gg).
The names of vehicles, people, objects, items, parts and slots (`src/data.h`, `src/parts.h`, `src/attachments.inc`), and how the gearbox, weapon parts, script memory and several other features work. The way weapon parts are added is by Maxello1.

## GTA VI Landmarks Data (CC BY 4.0)

By gtadb.org and contributors, licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
The places in `src/data.h`. Changes: reformatted, and a few left out.

## The MIT License, for ViceHook and Kerosene

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
