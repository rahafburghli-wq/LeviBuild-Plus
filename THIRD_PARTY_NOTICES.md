# Third-party notices

## BedrockTools Android SDK references

LeviBuild+ uses independently written Android preview code informed by public
signature patterns and renderer/world layout references from:

- Project: https://github.com/QYCottage/BedrockTools
- Reference release: v1.5.17
- License: MIT
- Copyright: (c) 2026 RadiantByte

The relevant public references are the RenderLevel, tessellator and mesh
render signatures, plus Android renderer/world offsets. LeviBuild+ does not
link against BedrockTools or bundle its binary.

MIT License

Copyright (c) 2026 RadiantByte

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
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.


## Bedrock 1.26.70.3 Android ARM64 ABI reference

The updated render and block-placement signature patterns, plus the game object layout and function ABI cross-checks, were verified against the public Android implementation and documentation in:

- Project: https://github.com/M-yer/BE-Matica
- Referenced game build: Minecraft Bedrock 1.26.70.3, Android ARM64
- Project license: GNU GPL-3.0

LeviBuild+ does not bundle BE-Matica or link its binaries. The project uses the public version-specific compatibility information as a reference; its preview and guarded shape-placement integration is maintained in this repository.
