# Third-Party Software

## TONE3000

The pitch engine in `src/PitchShift.cpp` and `src/PitchShift.h` and the DSP
tests in `tests/PitchShiftTests.cpp` and `tests/test_helpers.h` are adapted
from [tone3000-plugin](https://github.com/tone-3000/tone3000-plugin).
The original MIT notice follows.

MIT License

Copyright (c) 2026 TONE3000.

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

## JUCE

Puke Pitch uses JUCE 9.0.7 for the plugin, interface and DSP support.
JUCE modules are available under AGPLv3 or a separate commercial JUCE
license. See the [JUCE license terms](https://github.com/juce-framework/JUCE/blob/9.0.7/LICENSE.md).

## GoogleTest

The optional test executable uses GoogleTest 1.15.2 under the
[BSD 3-Clause License](https://github.com/google/googletest/blob/v1.15.2/LICENSE).
