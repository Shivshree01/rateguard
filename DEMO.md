# RateGuard demo script (about 5 minutes)

Run all commands from the project folder in PowerShell.

## 0. Before you start
    .\build.ps1
Expect `99/99 tests passed`. Have `bench_results.csv` ready to open later.

## 1. The core idea (30 s)
"RateGuard is a checkpoint in front of an API. Each request is allowed or rejected against a per-client limit.
There are several algorithms, and the project implements, tests and compares them."

## 2. The flaw in the simplest algorithm (60 s)
    .\build\demo.exe
Limit: 5 requests per minute. Traffic: 5 requests at t=59.999 s and 5 more at t=60.000 s.

    FixedWindow: allowed 10 of 10
    SlidingWindowLog: allowed 5 of 10
    SlidingWindowCounter: allowed 5 of 10
    TokenBucket: allowed 5 of 10

Say: "Fixed Window resets its counter at the window edge, so it lets through twice the limit.
The others look at the last 60 seconds from now, or at a token balance."

## 3. Same story at scale, reproducibly (60 s)
    .\build\sim.exe --pattern boundary --clients 10 --requests 10000 --limit 5
Fixed Window: 500 accepted. Sliding Window Log: 250. Run it again to show the output is identical.
Say: "The workload is generated once from a seed with our own random generator,
then replayed through every algorithm, so the comparison is fair and repeatable."

## 4. Benchmarks (90 s)
    .\build\bench.exe --quick
Point at three things: the Rank column (merge sort by throughput); the Memory column (Sliding Window Log
is far larger because it stores timestamps); the Accept% column
("higher is not better, each algorithm enforces a different rule").
Open `bench_results.csv` in Excel to show the report is exportable.

## 5. Engineering quality (60 s)
- "99 tests, including edge cases run against all four algorithms."
- Show `tests\test_edge_cases.cpp`, the "time going backwards" test.
  "Day 5 found a real bug: the Token Bucket credited the same elapsed time twice if a timestamp arrived out of order."
- "A FakeClock lets tests cover minutes of behaviour instantly."
- "Memory is measured with a replacement operator new, not process memory, so it isolates the algorithm's own state."

## Likely questions
- **Why four algorithms?** Each trades accuracy, memory and burst tolerance differently; the project measures that.
- **Why integer milliseconds?** Floating-point error would make exact-boundary behaviour untestable.
- **Why your own random generator?** The standard library's distributions are not specified exactly, so the same
  seed could give different traffic on different compilers.
- **Why is Sliding Window Counter not exactly the Log?** It estimates, assuming the previous window's requests were evenly spread.
- **What next?** HTTP middleware, thread safety, persistence, a dashboard, distributed limiting.