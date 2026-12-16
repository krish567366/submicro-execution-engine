#include <gtest/gtest.h>
#include "avellaneda_stoikov.hpp"
#include <cmath>

namespace {

TEST(AvellanedaStoikovTest, BasicQuoteCalculation) {
    hft::DynamicMMStrategy strategy(
        0.1,    // risk_aversion
        0.2,    // volatility
        300.0,  // time_horizon
        0.5,    // order_arrival_rate
        0.01,   // tick_size
        1000    // system_latency_ns
    );

    auto quotes = strategy.calculate_quotes(100.0, 0, 300.0, 0.001);

    EXPECT_GT(quotes.bid_price, 0.0);
    EXPECT_GT(quotes.ask_price, quotes.bid_price);
    EXPECT_GT(quotes.spread, 0.0);
    EXPECT_DOUBLE_EQ(quotes.mid_price, 100.0);
}

TEST(AvellanedaStoikovTest, InventorySkew) {
    hft::DynamicMMStrategy strategy(
        0.1, 0.2, 300.0, 0.5, 0.01, 1000
    );

    auto quotes_positive = strategy.calculate_quotes(100.0, 500, 300.0, 0.001);
    auto quotes_negative = strategy.calculate_quotes(100.0, -500, 300.0, 0.001);
    auto quotes_zero = strategy.calculate_quotes(100.0, 0, 300.0, 0.001);

    EXPECT_GE(quotes_positive.spread, quotes_zero.spread);
    EXPECT_GE(quotes_negative.spread, quotes_zero.spread);
}

TEST(AvellanedaStoikovTest, LatencyCost) {
    hft::DynamicMMStrategy strategy(
        0.1, 0.2, 300.0, 0.5, 0.01, 1000
    );

    double latency_cost = strategy.calculate_latency_cost(0.2, 100.0);
    EXPECT_GT(latency_cost, 0.0);

    EXPECT_TRUE(strategy.should_quote(0.05, 0.02));
    EXPECT_FALSE(strategy.should_quote(0.01, 0.02));
}

TEST(AvellanedaStoikovTest, ParameterUpdates) {
    hft::DynamicMMStrategy strategy(
        0.1, 0.2, 300.0, 0.5, 0.01, 1000
    );

    strategy.set_risk_aversion(0.2);
    EXPECT_NEAR(strategy.get_risk_aversion(), 0.2, 1e-6);

    strategy.set_volatility(0.3);
    EXPECT_NEAR(strategy.get_volatility(), 0.3, 1e-6);
}

TEST(AvellanedaStoikovTest, EdgeCases) {
    hft::DynamicMMStrategy strategy(
        0.1, 0.2, 300.0, 0.5, 0.01, 1000
    );

    auto quotes_expired = strategy.calculate_quotes(100.0, 0, 0.0, 0.001);
    EXPECT_DOUBLE_EQ(quotes_expired.bid_price, 0.0);
    EXPECT_DOUBLE_EQ(quotes_expired.ask_price, 0.0);

    auto quotes_invalid = strategy.calculate_quotes(0.0, 0, 300.0, 0.001);
    EXPECT_DOUBLE_EQ(quotes_invalid.bid_price, 0.0);
    EXPECT_DOUBLE_EQ(quotes_invalid.ask_price, 0.0);
}

} // namespace
