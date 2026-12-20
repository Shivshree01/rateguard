# RateGuard

API rate-limiting engine in C++17 with interchangeable algorithms, a controllable test clock,
a seeded traffic simulator, and a benchmark report (speed, memory, CSV export).

## Build and run

Windows (PowerShell, needs g++ from MSYS2 or MSVC): builds, runs the tests, then the demo and simulator.

    .\build.ps1            # build + test + demo + simulator
    .\build.ps1 -Bench     # also run a quick benchmark

Any platform with CMake:

    cmake -B build
    cmake --build build --config Release
    ctest --test-dir build          # runs rateguard_tests

Executables: `rateguard_demo`, `rateguard_sim`, `rateguard_bench`, `rateguard_tests`.

## Algorithms
| Algorithm | Time / client | Memory / client | Boundary burst? |
|---|---|---|---|
| FixedWindow | O(1) | O(1) | Yes, up to 2x limit |
| SlidingWindowLog | O(1) amortized | O(limit) | No (exact) |
| SlidingWindowCounter | O(1) | O(1) | Mostly no (estimate) |
| TokenBucket | O(1) | O(1) | Allows a burst of `limit`, then the average rate |

## Design decisions
- Time is integer milliseconds. Limiters receive `now` as a parameter; tests use `FakeClock`.
- Only allowed requests count. Rejected requests never consume quota or tokens.
- FixedWindow: windows are aligned to multiples of the window length. t = k*W starts window k.
- SlidingWindowLog: a request counts for the interval (now - W, now]. A timestamp exactly W ms old
  has expired (`<=`, not `<`).
- SlidingWindowCounter: estimate = previous * (fraction of previous window still inside) + current.
  Reject when estimate >= limit.
- TokenBucket: capacity = limit; refill = limit tokens per window; starts full; fractional tokens
  (double); refill computed lazily at each request; 1e-9 epsilon against floating-point dust.
- Unknown client returns `Decision::UnknownClient`, not a rate-limit rejection.
- Config is immutable once registered. Invalid configs (limit <= 0, window <= 0, empty key,
  duplicate key) are refused at registration.
## Simulator (Day 3)

    rateguard_sim --pattern boundary --clients 10 --requests 10000 --limit 5
    rateguard_sim --pattern burst --skew
    rateguard_sim --algo log --pattern steady --seed 7
    rateguard_sim --help

Patterns: `steady` (evenly spaced), `burst` (one short burst per window), `boundary`
(bursts straddling odd window edges: half just before, half just after).
`--skew` makes 20% of clients send 80% of the traffic.

Reproducibility: a workload is generated once from a seed, using our own random generator
(`Rng`, SplitMix64) so the same seed gives the same traffic on every compiler, then replayed
through every algorithm. Replay order is time order.

Boundary pattern uses only odd edges (1W, 3W, 5W...) so each burst has a quiet window on both
sides. Otherwise every window would contain two bursts and Fixed Window would not show its flaw.

## Benchmark (Day 4)

    rateguard_bench --quick
    rateguard_bench --patterns burst --scales 1000,10000 --csv results.csv

Every algorithm replays the identical workload. The report ranks by throughput (own merge sort),
shows peak heap memory (a replacement `operator new` counts only the algorithm's own state) and
writes a CSV. Build with optimisation (`-O2` / Release) for meaningful numbers.



- Time going backwards or negative never creates extra capacity (all four algorithms).
- Unknown API keys get no per-client state; the logger stores at most 64 characters of such a key.
- Command-line numbers are range-checked before narrowing to `int`; a flag with a missing value,
  a repeated flag, a typo'd flag or a stray word is an error, never a silent default.
- The allocation hook refuses sizes that would wrap around when its header is added.
- Not covered yet (deferred): thread safety, persistence, an HTTP layer.
