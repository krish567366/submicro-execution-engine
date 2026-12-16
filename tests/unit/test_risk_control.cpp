#include <gtest/gtest.h>
#include "risk_control.hpp"
#include <thread>
#include <vector>

namespace {

TEST(RiskControlTest, BasicPreTradeChecks) {
    hft::RiskControl risk(1000, 10000.0, 50000.0);

    hft::Order order(12345, 1, hft::Side::BUY, 100.0, 50);

    EXPECT_TRUE(risk.check_pre_trade_limits(order, 0));
    EXPECT_FALSE(risk.check_pre_trade_limits(order, 980)); // 1030 > 1000

    hft::Order large_order(12346, 1, hft::Side::BUY, 200.0, 300); // Value = 60000 > 50000
    EXPECT_FALSE(risk.check_pre_trade_limits(large_order, 0));
}

TEST(RiskControlTest, RegimeBasedLimits) {
    hft::RiskControl risk(1000, 10000.0, 50000.0);

    EXPECT_EQ(risk.get_current_regime(), hft::MarketRegime::NORMAL);
    EXPECT_EQ(risk.get_max_position(), 1000);

    risk.set_regime_multiplier(0.6);
    EXPECT_EQ(risk.get_current_regime(), hft::MarketRegime::ELEVATED_VOLATILITY);
    EXPECT_EQ(risk.get_max_position(), 700);

    risk.set_regime_multiplier(1.5);
    EXPECT_EQ(risk.get_current_regime(), hft::MarketRegime::HIGH_STRESS);
    EXPECT_EQ(risk.get_max_position(), 400);

    risk.set_regime_multiplier(2.5);
    EXPECT_EQ(risk.get_current_regime(), hft::MarketRegime::HALTED);
    EXPECT_EQ(risk.get_max_position(), 0);
}

TEST(RiskControlTest, KillSwitch) {
    hft::RiskControl risk(1000, 1000.0, 50000.0);

    EXPECT_FALSE(risk.is_kill_switch_triggered());

    hft::Order order(12345, 1, hft::Side::BUY, 100.0, 50);
    EXPECT_TRUE(risk.check_pre_trade_limits(order, 0));

    risk.trigger_kill_switch();
    EXPECT_TRUE(risk.is_kill_switch_triggered());
    EXPECT_FALSE(risk.check_pre_trade_limits(order, 0));

    risk.reset_kill_switch("EMERGENCY_RESET");
    EXPECT_FALSE(risk.is_kill_switch_triggered());
    EXPECT_TRUE(risk.check_pre_trade_limits(order, 0));
}

TEST(RiskControlTest, PnlAndLossLimits) {
    hft::RiskControl risk(1000, 500.0, 50000.0);

    EXPECT_DOUBLE_EQ(risk.get_total_pnl(), 0.0);

    risk.update_pnl(100.0);
    EXPECT_DOUBLE_EQ(risk.get_total_pnl(), 100.0);

    risk.update_pnl(-50.0);
    EXPECT_DOUBLE_EQ(risk.get_total_pnl(), 50.0);

    risk.update_pnl(-600.0); // Total P&L = -550.0 < -500.0 threshold
    EXPECT_DOUBLE_EQ(risk.get_total_pnl(), -550.0);
    EXPECT_TRUE(risk.is_kill_switch_triggered());
}

TEST(RiskControlTest, PositionTracking) {
    hft::RiskControl risk(1000, 10000.0, 50000.0);

    EXPECT_EQ(risk.get_current_position(), 0);

    risk.update_position(hft::Side::BUY, 100);
    EXPECT_EQ(risk.get_current_position(), 100);

    risk.update_position(hft::Side::SELL, 50);
    EXPECT_EQ(risk.get_current_position(), 50);

    risk.update_position(hft::Side::SELL, 200);
    EXPECT_EQ(risk.get_current_position(), -150);
}

TEST(RiskControlTest, DailyTradeLimits) {
    hft::RiskControl risk(1000, 10000.0, 50000.0);

    EXPECT_EQ(risk.get_daily_trade_count(), 0u);

    for (uint64_t i = 1; i <= 5; ++i) {
        risk.increment_trade_count();
        EXPECT_EQ(risk.get_daily_trade_count(), i);
    }

    risk.reset_daily_counters();
    EXPECT_EQ(risk.get_daily_trade_count(), 0u);
    EXPECT_DOUBLE_EQ(risk.get_total_pnl(), 0.0);
}

TEST(RiskControlTest, SafeQuoteSize) {
    hft::RiskControl risk(1000, 10000.0, 50000.0);

    EXPECT_DOUBLE_EQ(risk.get_safe_quote_size(0, 100.0), 100.0);
    EXPECT_DOUBLE_EQ(risk.get_safe_quote_size(500, 100.0), 50.0);
    EXPECT_DOUBLE_EQ(risk.get_safe_quote_size(1000, 100.0), 0.0);
    EXPECT_DOUBLE_EQ(risk.get_safe_quote_size(1200, 100.0), 0.0);
}

TEST(RiskControlTest, UnwindRecommendations) {
    hft::RiskControl risk(1000, 10000.0, 50000.0);

    EXPECT_EQ(risk.get_unwind_recommendation(500), 0);
    EXPECT_EQ(risk.get_unwind_recommendation(900), 400);
    EXPECT_EQ(risk.get_unwind_recommendation(-850), -350);
}

TEST(RiskControlTest, ConcurrentAccess) {
    hft::RiskControl risk(10000, 100000.0, 500000.0);

    const int num_threads = 4;
    const int updates_per_thread = 1000;

    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&risk, updates_per_thread]() {
            for (int i = 0; i < updates_per_thread; ++i) {
                risk.update_pnl(1.0);
                risk.update_position(hft::Side::BUY, 1);
                risk.increment_trade_count();
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_DOUBLE_EQ(risk.get_total_pnl(), static_cast<double>(num_threads * updates_per_thread));
    EXPECT_EQ(risk.get_current_position(), num_threads * updates_per_thread);
    EXPECT_EQ(risk.get_daily_trade_count(), static_cast<uint64_t>(num_threads * updates_per_thread));
}

} // namespace
