#include <gtest/gtest.h>
#include "lockfree_queue.hpp"
#include <thread>
#include <vector>

namespace {

TEST(LockFreeQueueTest, BasicOperations) {
    hft::SPSCQueue<int, 8> queue;

    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0u);

    int value = 0;
    EXPECT_TRUE(queue.push(42));
    EXPECT_FALSE(queue.empty());
    EXPECT_EQ(queue.size(), 1u);

    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 42);
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0u);
}

TEST(LockFreeQueueTest, CapacityLimits) {
    hft::SPSCQueue<int, 4> queue; // Usable capacity = 3 (power of 2 - 1)

    EXPECT_TRUE(queue.push(1));
    EXPECT_TRUE(queue.push(2));
    EXPECT_TRUE(queue.push(3));
    EXPECT_EQ(queue.size(), 3u);

    EXPECT_FALSE(queue.push(4));
    EXPECT_EQ(queue.size(), 3u);

    int value = 0;
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 1);
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 2);
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 3);
    EXPECT_TRUE(queue.empty());
}

TEST(LockFreeQueueTest, FifoOrder) {
    hft::SPSCQueue<int, 8> queue;

    for (int i = 1; i <= 5; ++i) {
        EXPECT_TRUE(queue.push(i));
    }

    int value = 0;
    for (int i = 1; i <= 5; ++i) {
        EXPECT_TRUE(queue.pop(value));
        EXPECT_EQ(value, i);
    }

    EXPECT_TRUE(queue.empty());
}

TEST(LockFreeQueueTest, EmptyPop) {
    hft::SPSCQueue<int, 8> queue;

    int value = 0;
    EXPECT_FALSE(queue.pop(value));
}

TEST(LockFreeQueueTest, Wraparound) {
    hft::SPSCQueue<int, 4> queue;

    EXPECT_TRUE(queue.push(1));
    EXPECT_TRUE(queue.push(2));
    EXPECT_TRUE(queue.push(3));

    int value = 0;
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 1);
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 2);

    EXPECT_TRUE(queue.push(4));
    EXPECT_TRUE(queue.push(5));

    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 3);
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 4);
    EXPECT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 5);

    EXPECT_TRUE(queue.empty());
}

TEST(LockFreeQueueTest, ComplexTypes) {
    struct TestStruct {
        int a;
        double b;
        bool operator==(const TestStruct& other) const {
            return a == other.a && b == other.b;
        }
    };

    hft::SPSCQueue<TestStruct, 8> queue;

    TestStruct input{42, 3.14};
    TestStruct output{0, 0.0};

    EXPECT_TRUE(queue.push(input));
    EXPECT_TRUE(queue.pop(output));
    EXPECT_EQ(input, output);
}

TEST(LockFreeQueueTest, ConcurrentAccess) {
    hft::SPSCQueue<int, 1024> queue;
    const int num_items = 10000;

    std::vector<int> produced;
    std::vector<int> consumed;
    produced.reserve(num_items);
    consumed.reserve(num_items);

    std::thread producer([&]() {
        for (int i = 0; i < num_items; ++i) {
            while (!queue.push(i)) {
                std::this_thread::yield();
            }
            produced.push_back(i);
        }
    });

    std::thread consumer([&]() {
        for (int i = 0; i < num_items; ++i) {
            int value = 0;
            while (!queue.pop(value)) {
                std::this_thread::yield();
            }
            consumed.push_back(value);
        }
    });

    producer.join();
    consumer.join();

    EXPECT_EQ(produced.size(), static_cast<size_t>(num_items));
    EXPECT_EQ(consumed.size(), static_cast<size_t>(num_items));
    EXPECT_EQ(produced, consumed);
}

} // namespace
