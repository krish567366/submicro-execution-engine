#include <gtest/gtest.h>
#include "metrics_collector.hpp"
#include <thread>
#include <vector>
#include <chrono>
#include <cmath>
#include <fstream>
#include <filesystem>

namespace {

TEST(MetricsCollectorTest, BasicMetricsUpdates) {
    MetricsCollector collector;

    auto& metrics = collector.get_metrics();
    EXPECT_EQ(metrics.current_position.load(), 0);
    EXPECT_DOUBLE_EQ(metrics.total_pnl.load(), 0.0);
    EXPECT_EQ(metrics.orders_sent.load(), 0u);

    collector.update_market_data(100.0, 99.5, 100.5);
    EXPECT_DOUBLE_EQ(metrics.mid_price.load(), 100.0);
    EXPECT_DOUBLE_EQ(metrics.bid_price.load(), 99.5);
    EXPECT_DOUBLE_EQ(metrics.ask_price.load(), 100.5);
    EXPECT_NEAR(metrics.spread_bps.load(), 100.0, 0.1);

    collector.update_position(100, 50.0, 25.0);
    EXPECT_EQ(metrics.current_position.load(), 100);
    EXPECT_DOUBLE_EQ(metrics.unrealized_pnl.load(), 50.0);
    EXPECT_DOUBLE_EQ(metrics.realized_pnl.load(), 25.0);
    EXPECT_DOUBLE_EQ(metrics.total_pnl.load(), 75.0);

    collector.update_cycle_latency(15.5);
    EXPECT_DOUBLE_EQ(metrics.avg_cycle_latency_us.load(), 15.5);
    EXPECT_DOUBLE_EQ(metrics.max_cycle_latency_us.load(), 15.5);
    EXPECT_DOUBLE_EQ(metrics.min_cycle_latency_us.load(), 15.5);

    collector.update_cycle_latency(20.0);
    EXPECT_DOUBLE_EQ(metrics.avg_cycle_latency_us.load(), 20.0);
    EXPECT_DOUBLE_EQ(metrics.max_cycle_latency_us.load(), 20.0);
    EXPECT_DOUBLE_EQ(metrics.min_cycle_latency_us.load(), 15.5);
}

TEST(MetricsCollectorTest, OrderCounters) {
    MetricsCollector collector;
    auto& metrics = collector.get_metrics();

    EXPECT_EQ(metrics.orders_sent.load(), 0u);
    EXPECT_EQ(metrics.orders_filled.load(), 0u);
    EXPECT_EQ(metrics.orders_rejected.load(), 0u);

    collector.increment_orders_sent();
    collector.increment_orders_sent();
    EXPECT_EQ(metrics.orders_sent.load(), 2u);

    collector.increment_orders_filled();
    collector.increment_orders_filled();
    collector.increment_orders_filled();
    EXPECT_EQ(metrics.orders_filled.load(), 3u);

    collector.increment_orders_rejected();
    EXPECT_EQ(metrics.orders_rejected.load(), 1u);
}

TEST(MetricsCollectorTest, HawkesIntensity) {
    MetricsCollector collector;
    auto& metrics = collector.get_metrics();

    collector.update_hawkes_intensity(2.5, 1.8);
    EXPECT_DOUBLE_EQ(metrics.buy_intensity.load(), 2.5);
    EXPECT_DOUBLE_EQ(metrics.sell_intensity.load(), 1.8);
    EXPECT_NEAR(metrics.intensity_imbalance.load(), (2.5 - 1.8) / (2.5 + 1.8), 0.01);

    collector.update_hawkes_intensity(2.0, 2.0);
    EXPECT_NEAR(metrics.intensity_imbalance.load(), 0.0, 0.001);
}

TEST(MetricsCollectorTest, RiskMetrics) {
    MetricsCollector collector;
    auto& metrics = collector.get_metrics();

    collector.update_risk(2, 0.6, 85.5);
    EXPECT_EQ(metrics.current_regime.load(), 2);
    EXPECT_DOUBLE_EQ(metrics.regime_multiplier.load(), 0.6);
    EXPECT_DOUBLE_EQ(metrics.position_limit_usage.load(), 85.5);
}

TEST(MetricsCollectorTest, Snapshots) {
    MetricsCollector collector(100);

    collector.update_market_data(100.0, 99.5, 100.5);
    collector.update_position(50, 25.0, 10.0);
    collector.update_hawkes_intensity(3.0, 2.0);
    collector.update_risk(1, 0.8, 50.0);
    collector.increment_orders_sent();
    collector.increment_orders_filled();

    collector.take_snapshot();

    auto snapshots = collector.get_recent_snapshots(10);
    ASSERT_EQ(snapshots.size(), 1u);

    const auto& snap = snapshots[0];
    EXPECT_DOUBLE_EQ(snap.mid_price, 100.0);
    EXPECT_EQ(snap.position, 50);
    EXPECT_DOUBLE_EQ(snap.pnl, 35.0);
    EXPECT_EQ(snap.orders_sent, 1u);
    EXPECT_EQ(snap.orders_filled, 1u);
    EXPECT_EQ(snap.regime, 1);
}

TEST(MetricsCollectorTest, SnapshotHistory) {
    MetricsCollector collector(5);

    for (int i = 0; i < 10; ++i) {
        collector.update_position(i, 0.0, 0.0);
        collector.take_snapshot();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    auto snapshots = collector.get_recent_snapshots(10);
    ASSERT_EQ(snapshots.size(), 5u);

    for (size_t i = 0; i < snapshots.size(); ++i) {
        EXPECT_EQ(snapshots[i].position, static_cast<int64_t>(5 + i));
    }
}

TEST(MetricsCollectorTest, CsvExport) {
    MetricsCollector collector(10);

    collector.update_market_data(100.0, 99.5, 100.5);
    collector.update_position(100, 50.0, 25.0);
    collector.take_snapshot();

    collector.update_market_data(101.0, 100.5, 101.5);
    collector.update_position(150, 75.0, 30.0);
    collector.take_snapshot();

    const std::string filename = "test_metrics.csv";
    collector.export_to_csv(filename);

    ASSERT_TRUE(std::filesystem::exists(filename));

    std::ifstream file(filename);
    std::string line;

    std::getline(file, line);
    EXPECT_EQ(line, "timestamp_ns,mid_price,spread_bps,pnl,position,buy_intensity,sell_intensity,latency_us,orders_sent,orders_filled,regime,position_limit_usage");

    int data_lines = 0;
    while (std::getline(file, line)) {
        if (!line.empty()) {
            data_lines++;
        }
    }
    EXPECT_EQ(data_lines, 2);

    std::filesystem::remove(filename);
}

TEST(MetricsCollectorTest, SummaryStatistics) {
    MetricsCollector collector(10);

    collector.update_market_data(100.0, 99.5, 100.5);
    collector.update_position(0, 0.0, 0.0);
    collector.take_snapshot();

    collector.update_market_data(101.0, 100.5, 101.5);
    collector.update_position(100, 10.0, 5.0);
    collector.increment_orders_sent();
    collector.increment_orders_filled();
    collector.take_snapshot();

    collector.update_market_data(102.0, 101.5, 102.5);
    collector.update_position(50, 25.0, 15.0);
    collector.increment_orders_sent();
    collector.increment_orders_filled();
    collector.take_snapshot();

    auto stats = collector.get_summary();
    EXPECT_EQ(stats.total_trades, 2u);
    EXPECT_NEAR(stats.fill_rate, 1.0, 0.001);
    EXPECT_DOUBLE_EQ(stats.max_pnl, 40.0);
    EXPECT_DOUBLE_EQ(stats.min_pnl, 0.0);
    EXPECT_NEAR(stats.avg_pnl, 55.0 / 3.0, 0.001);
}

TEST(MetricsCollectorTest, ConcurrentAccess) {
    MetricsCollector collector(1000);

    const int num_threads = 4;
    const int updates_per_thread = 100;

    std::vector<std::thread> threads;

    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([&collector, updates_per_thread, t]() {
            for (int i = 0; i < updates_per_thread; ++i) {
                collector.update_position(t * 100 + i, i * 1.0, i * 0.5);
                collector.increment_orders_sent();
                if (i % 2 == 0) {
                    collector.increment_orders_filled();
                }
                collector.take_snapshot();
            }
        });
    }

    for (auto& thread : threads) {
        thread.join();
    }

    auto snapshots = collector.get_recent_snapshots(1000);
    EXPECT_GT(snapshots.size(), 0u);

    auto& metrics = collector.get_metrics();
    EXPECT_EQ(metrics.orders_sent.load(), static_cast<uint64_t>(num_threads * updates_per_thread));
    EXPECT_EQ(metrics.orders_filled.load(), static_cast<uint64_t>(num_threads * (updates_per_thread / 2)));
}

} // namespace
