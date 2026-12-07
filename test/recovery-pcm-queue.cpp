// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include "circular-buf.hpp"
#include <array>
#include <cstdio>

int main()
{
	CircularBuffer<4, 8> queue;
	std::array<uint8_t, 32> old_pcm, new_pcm, observed{};
	old_pcm.fill(0x11);
	new_pcm.fill(0x22);
	for(size_t cycle = 0; cycle < 50; ++cycle)
	{
		// Exercise a partial producer chunk and a partially consumed chunk.
		if(queue.Push(old_pcm.data(), 19) != 19 || queue.Pop(observed.data(), 3) != 3)
			return 1;
		queue.Flush();
		if(queue.Pop(observed.data(), 1) || queue.Push(new_pcm.data(), 32) != 32 ||
			queue.Pop(observed.data(), 32) != 32 || observed != new_pcm)
			return 1;
	}
	std::puts("PASS 50 PCM resets with partially consumed and partially written chunks");
}
