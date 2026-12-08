#include "bridge/spsc_ring.hpp"
#include <cstdlib>
#include <iostream>
#include <thread>

void check(bool value) { if (!value) { std::cerr << "check failed\n"; std::abort(); } }
int main() {
    bridge::SpscRing<4> ring;
    std::array<bridge::StereoFrame, 4> input{{{1, -1}, {2, -2}, {3, -3}, {4, -4}}};
    std::array<bridge::StereoFrame, 6> output;
    check(ring.pop(output) == 0);
    for (auto f : output) check(f.left == 0 && f.right == 0);
    check(!ring.push(output)); // Oversized block leaves queue unchanged.
    check(ring.push(input));
    check(!ring.push(input));
    check(ring.pop(std::span(output).first(2)) == 2);
    check(output[0].left == 1 && output[1].left == 2);
    check(ring.push(std::span(input).first(2))); // Physical wrap.
    check(ring.pop(output) == 4);
    check(output[0].left == 3 && output[1].left == 4);
    check(output[2].left == 1 && output[3].left == 2);
    check(output[4].left == 0 && output[5].right == 0);

    bridge::SpscRing<128> concurrent;
    constexpr int frames = 1000000;
    std::thread producer([&] {
        for (int i = 1; i <= frames; ++i) {
            const bridge::StereoFrame f{float(i), -float(i)};
            while (!concurrent.push({&f, 1})) std::this_thread::yield();
        }
    });
    for (int i = 1; i <= frames; ++i) {
        bridge::StereoFrame f;
        while (concurrent.pop({&f, 1}) == 0) std::this_thread::yield();
        check(f.left == float(i) && f.right == -float(i));
    }
    producer.join();
}
