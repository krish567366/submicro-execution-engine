# Remaining Risks

This repository is a research and simulation project. Passing its unit tests
does not establish production readiness or the safety of live trading.

## Platform and performance

- The current development environment is Apple Silicon/macOS. CMake disables
  production-specific optimizations there; Linux/x86-64 production performance
  and hardware-specific paths have not been verified by this test run.
- Latency values in examples and documentation are machine-, compiler-, and
  workload-dependent measurements, not service-level guarantees. Re-run
  benchmarks on the intended deployment hardware before drawing conclusions.
- The FPGA inference component is a software simulation. It does not execute on
  FPGA hardware or validate a hardware bitstream.

## Trading and integration

- Exchange connectivity, credentials, market-data quality, and order execution
  behavior must be independently validated for each venue and deployment.
- Backtest results depend on the supplied data and simulation assumptions;
  they do not predict future performance or account for every live-market
  condition.
- Risk controls and kill-switch behavior need operational review and failure
  testing before any live use. No test suite can guarantee loss prevention.

## Verification boundaries

- CMake/CTest verifies the locally buildable targets and tests only. It does
  not provide hardware-in-the-loop, exchange certification, security review,
  or regulatory approval.
- The test environment and commands are described in the repository README.
  Re-run the full suite after changing compiler, platform, dependencies, or
  build options.
