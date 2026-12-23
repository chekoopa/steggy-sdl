/* 
Copyright (C) 1997 - 2002, Makoto Matsumoto and Takuji Nishimura,
All rights reserved.                          

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

1. Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

3. The names of its contributors may not be used to endorse or promote 
products derived from this software without specific prior written 
permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.


Any feedback is very welcome.
http://www.math.sci.hiroshima-u.ac.jp/~m-mat/MT/emt.html
email: m-mat @ math.sci.hiroshima-u.ac.jp (remove space)
*/

#include "LegacyMTRand.h"

Sexy::LegacyMTRand::LegacyMTRand(std::uint32_t seed)
{
    state_[0] = seed ? seed : 4357;
    // EXE 0x442D90, predates the 2002 initialization in the available framework.
    for (unsigned i = 1; i < state_.size(); ++i) { state_[i] = state_[i-1] * 69069u; }
}

std::uint32_t Sexy::LegacyMTRand::Next()
{
    constexpr std::uint32_t mag01[2] = {0,0x9908b0dfu};
    if (index_ >= state_.size()) {
        unsigned i = 0;
        for (; i < 227; ++i) {
            const auto y = (state_[i] & 0x80000000u) | (state_[i+1] & 0x7fffffffu);
            state_[i] = state_[i+397] ^ (y >> 1) ^ mag01[y & 1];
        }
        for (; i < 623; ++i) {
            const auto y = (state_[i] & 0x80000000u) | (state_[i+1] & 0x7fffffffu);
            state_[i] = state_[i-227] ^ (y >> 1) ^ mag01[y & 1];
        }
        const auto y = (state_[623] & 0x80000000u) | (state_[0] & 0x7fffffffu);
        state_[623] = state_[396] ^ (y >> 1) ^ mag01[y & 1];
        index_ = 0;
    }
    auto y = state_[index_++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    y ^= y >> 18;
    return y & 0x7fffffffu;
}
