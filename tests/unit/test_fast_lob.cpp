#include <gtest/gtest.h>
#include "fast_lob.hpp"
#include <vector>
#include <algorithm>

namespace {

TEST(FastLOBTest, ArrayBasedOrderBookBasic) {
    hft::ArrayBasedOrderBook<10> book;

    EXPECT_EQ(book.get_best_bid(), nullptr);
    EXPECT_EQ(book.get_best_ask(), nullptr);

    book.update_bid(100.0, 10.0, 1);
    book.update_bid(99.5, 20.0, 2);
    book.update_bid(99.0, 15.0, 1);

    book.update_ask(100.5, 12.0, 1);
    book.update_ask(101.0, 25.0, 3);
    book.update_ask(101.5, 8.0, 1);

    auto best_bid = book.get_best_bid();
    auto best_ask = book.get_best_ask();

    ASSERT_NE(best_bid, nullptr);
    EXPECT_DOUBLE_EQ(best_bid->price, 100.0);
    EXPECT_DOUBLE_EQ(best_bid->quantity, 10.0);

    ASSERT_NE(best_ask, nullptr);
    EXPECT_DOUBLE_EQ(best_ask->price, 100.5);
    EXPECT_DOUBLE_EQ(best_ask->quantity, 12.0);
}

TEST(FastLOBTest, TopLevelsRetrieval) {
    hft::ArrayBasedOrderBook<20> book;

    book.update_bid(100.0, 10.0, 1);
    book.update_bid(99.5, 20.0, 2);
    book.update_bid(99.0, 15.0, 1);
    book.update_bid(98.5, 30.0, 3);
    book.update_bid(98.0, 25.0, 2);

    book.update_ask(100.5, 12.0, 1);
    book.update_ask(101.0, 25.0, 3);
    book.update_ask(101.5, 8.0, 1);
    book.update_ask(102.0, 18.0, 2);
    book.update_ask(102.5, 22.0, 4);

    std::vector<hft::FastPriceLevel> bids, asks;

    book.get_top_bids(3, bids);
    ASSERT_EQ(bids.size(), 3u);
    EXPECT_DOUBLE_EQ(bids[0].price, 100.0);
    EXPECT_DOUBLE_EQ(bids[1].price, 99.5);
    EXPECT_DOUBLE_EQ(bids[2].price, 99.0);

    book.get_top_asks(3, asks);
    ASSERT_EQ(asks.size(), 3u);
    EXPECT_DOUBLE_EQ(asks[0].price, 100.5);
    EXPECT_DOUBLE_EQ(asks[1].price, 101.0);
    EXPECT_DOUBLE_EQ(asks[2].price, 101.5);
}

TEST(FastLOBTest, LevelUpdates) {
    hft::ArrayBasedOrderBook<10> book;

    book.update_bid(100.0, 10.0, 1);
    auto best_bid = book.get_best_bid();
    ASSERT_NE(best_bid, nullptr);
    EXPECT_DOUBLE_EQ(best_bid->price, 100.0);
    EXPECT_DOUBLE_EQ(best_bid->quantity, 10.0);

    book.update_bid(100.0, 25.0, 2);
    best_bid = book.get_best_bid();
    ASSERT_NE(best_bid, nullptr);
    EXPECT_DOUBLE_EQ(best_bid->price, 100.0);
    EXPECT_DOUBLE_EQ(best_bid->quantity, 25.0);

    book.update_bid(100.0, 0.0, 0);
    EXPECT_EQ(book.get_best_bid(), nullptr);
}

TEST(FastLOBTest, FastLOBReconstructor) {
    hft::FastLOBReconstructor reconstructor("TEST");

    EXPECT_TRUE(reconstructor.process_update(1, 0, 1001, 100.0, 10.0, true));
    EXPECT_TRUE(reconstructor.process_update(2, 0, 1002, 99.5, 20.0, true));
    EXPECT_TRUE(reconstructor.process_update(3, 0, 2001, 100.5, 15.0, false));
    EXPECT_TRUE(reconstructor.process_update(4, 0, 2002, 101.0, 25.0, false));

    auto bbo = reconstructor.get_bbo();
    ASSERT_NE(bbo.first, nullptr);
    EXPECT_DOUBLE_EQ(bbo.first->price, 100.0);
    ASSERT_NE(bbo.second, nullptr);
    EXPECT_DOUBLE_EQ(bbo.second->price, 100.5);

    EXPECT_TRUE(reconstructor.process_update(5, 1, 1001, 99.8, 15.0, true));
    bbo = reconstructor.get_bbo();
    ASSERT_NE(bbo.first, nullptr);
    EXPECT_DOUBLE_EQ(bbo.first->price, 99.8);

    EXPECT_TRUE(reconstructor.process_update(6, 3, 1002, 0.0, 10.0, true));
    EXPECT_TRUE(reconstructor.process_update(7, 2, 2001, 0.0, 0.0, false));
}

TEST(FastLOBTest, SequenceValidation) {
    hft::FastLOBReconstructor reconstructor("TEST");

    EXPECT_TRUE(reconstructor.process_update(1, 0, 1001, 100.0, 10.0, true));
    EXPECT_FALSE(reconstructor.process_update(3, 0, 1002, 99.5, 20.0, true));
    EXPECT_TRUE(reconstructor.process_update(2, 0, 1002, 99.5, 20.0, true));
}

TEST(FastLOBTest, OrderAggregation) {
    hft::FastLOBReconstructor reconstructor("TEST");

    EXPECT_TRUE(reconstructor.process_update(1, 0, 1001, 100.0, 10.0, true));
    EXPECT_TRUE(reconstructor.process_update(2, 0, 1002, 100.0, 15.0, true));
    EXPECT_TRUE(reconstructor.process_update(3, 0, 1003, 100.0, 5.0, true));

    EXPECT_TRUE(reconstructor.process_update(4, 0, 2001, 101.0, 12.0, false));
    EXPECT_TRUE(reconstructor.process_update(5, 0, 2002, 101.0, 8.0, false));

    auto bbo = reconstructor.get_bbo();
    ASSERT_NE(bbo.first, nullptr);
    EXPECT_DOUBLE_EQ(bbo.first->quantity, 30.0);
    ASSERT_NE(bbo.second, nullptr);
    EXPECT_DOUBLE_EQ(bbo.second->quantity, 20.0);
}

TEST(FastLOBTest, EdgeCases) {
    hft::ArrayBasedOrderBook<5> book;

    book.update_bid(100.0, 0.0, 0);
    EXPECT_EQ(book.get_best_bid(), nullptr);

    book.update_ask(101.0, -5.0, 1);
    EXPECT_EQ(book.get_best_ask(), nullptr);

    book.update_bid(100.0, 10.0, 1);
    book.update_ask(101.0, 15.0, 1);
    EXPECT_NE(book.get_best_bid(), nullptr);
    EXPECT_NE(book.get_best_ask(), nullptr);
}

} // namespace
