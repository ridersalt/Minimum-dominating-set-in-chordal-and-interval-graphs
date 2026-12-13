# - Evaluation Criteria

## + criteria:
- solution quality:

metric: ratio over exact solvers, exact solvers used as reference:

-- chordal: ilp (DP runs into memory issues with higher omega and thus can's be used as a general benchmark)

-- interval: ilp (for consistency with chordal as it doesn't exploit a class quality) and interval sweep when it fails (linear time)

**later note**: ilp not considered for the dmds_tune series as the very huge instances ran the risk of exceeding time/memory limits and sweep is way more efficent and fits the limits

- runtime:

metric: runtime of the algorithm: median over repition (seeds in dmds's case)

**later revision**: for dmds changed the metric to effective time (time to last improvement) to not disadvantage it because of fixed runtime (both metrics are recorded)

- scaling behaviour:

--runtime scaling: slope of the runtime over n parametrized by k/r
  
--memory scaling: limited resource, needs to be regulated, for this 14 was set as the DP omega cap
  *later revision after first tests: for further testing, a second test suite was created with a 16 omega cap to get a clearer picture of omega's influence on runtime and the dp to ilp switching cutoff

--change in optimality in a value range: to get a clear idea of when to switch methods for the solver
  omega as a secondary value: relevant for DP because of scaling off it directly as opposed to n for e.g. ilp -> results will be used to derivea switching rule

- memory requirements:

metric: peak memory of the process

- robustness across instance families:

metric: test solvers against a big spread of instances and record where it fails
  percentage of successful runs (especially extreme cases)

- predictability of runtime:

a time limit placed on dmds (30 s) and ilp (60 s) to keep runs restrained, will observe runs and increase if needed

ilp has a higher limit because it can finish early and 30 seconds seems reasonable from dmds (most of the original dmds paper instances that are not very huge generally tend to reach final solution below it)

DP has an omega cap that effectively caps its runtime (cap is 14. *later revision, tune2 series ran with 16)
  other solvers are near linear and thus don't run the risk of unpredictable spikes in runtime
  solve script to be run with 120s hard cap

**later revision**: second test suite cap increased to 300s to account for way bigger graphs

## + priority:
- hard conditions: valid solution, within the time limit, within the memory cap

- then based on:

--solution quality and runtime: cost/gain ratio both ways (favor small negative change in a metric if it is counterbalanced by a big positive change in the other): quality prioritized, example is 1% worse solution for 10 times faster

--scaling behaviour (lower scaling on a specifc value like n, omega or density)

--robustness

--behaviour in relation to omega

## + other specifications:
- failure: (*edited later to cover more cases after running the tests) out of memory or exceeding a cap (omega/time limit of the solve script), no solution in timelimit (ilp)

- solvers ran 3 times on each instance to confirm result with same parameters, except for dmds where seed change because it's performance is based on it and varying it would give a better report on the spread

- main values: median (to rule out outliers) + spread (values of other repetions/seeds, min-max used as it would display all 3 repetitions)

- values used for scaling: n, generator parameters k/r (related to density) and omega

# - Observations from the measurement data

Data: main tuning series (`results/tuning/`, 430 instances, n = 10 … 10⁴),
DP series (`results/tuning2/dp_tune/`, n ≈ 1000-1500, ω = 5 … 20),
size series (`results/tuning2/dmds_tune/`, n = 10⁴ … 10⁶).
All numbers are medians over 3 repetitions (DmDS: 3 seeds) unless stated otherwise.
Figures: `figures/pdf/`.

## + Correctness

-  The checker reported every returned set as dominating, in all series. [C3]: no
  disagreement between exact solvers and no heuristic below an exact optimum.

## + Exact solvers

- **The ILP scales steadily.** It solved every tuning instance, it stays below ~20 s at n = 10⁴.
  Fixed overhead ≈ 0.7-1 ms even at n = 10 (HiGHS setup), so on small instances its
  constant factor decides the ranking (runtime_all).
  Biggest point against it: memory, median 66 MB at n = 10⁴, up to 861 MB. (memory)

  
- **interval_sweep dominates on interval graphs.** Exact, and 29-450× faster than the
  ILP (median 82×), 0.7 s at n = 10⁶.

- **DP vs ILP: the ranking flips at ω ≈ 9-10.** 

from (dp_tune), median runtime:

  | ω | 8 | 9 | 10 | 11 |
  |---|---|---|---|---|
  | tree_dp [s] | 0.0029 | 0.0042 | 0.0109 | 0.0245 |
  | ilp [s] | 0.0066 | 0.0065 | 0.0091 | 0.0078 |

  The same crossover shows up in the main series across both classes and all n. (memory)

- **DP memory grows exponentially in ω.** 7.8 MB at ω = 10, 20 MB at 12, 145 MB at 14,
  637 MB at 16 (about ×3 per step). spike happen at 12 but runtime points at 9 being the best cutoff. The DP stops at the configured cap ( 14 in the main series, 16 in tuning2), not at a measured memory limit.

- **DP memory matches theory:** the 3^ω state table predicts ×3 per ω step. measured is indeed around ×3.

- **DP runtime is hard to predict at medium ω.** At equal ω the spread is large:
  ω = 14: 0.7-11.7 s, ω = 16: 18.7-78.8 s. The ILP barely varies. (dp_tune)

- **The ILP doesn't seem to depend on ω** (around 4-20 ms over ω=5…20 at fixed n). (dp_tune)

## + Heuristics

- **reduction is dirt-cheap but meaningful.** greedy_reduced is better than greedy on
  90 of 430 instances (chordal 65/230, interval 25/200), by up to 38 vertices, and is even
  faster (median 1.26× on chordal).
  (heuristics_quality_extra, runtime_heuristic)

- **Greedy is way better than its guarantee in these instances:** H(Δ+1) ≤ 8.0 on the tuning instances
  (max Δ = 1664), worst measured ratio 1.45.

- **Greedy quality bad with high density.** On interval graphs the ratio rises to
  1.16-1.35 at n = 10⁴, on chordal graphs it grows with k (1.17 at k = 50, n = 10⁴).
  (heuristics_quality_ratio)

- **peo_greedy is very good at its price on interval graphs, but horrendous on dense chordal
  graphs.** Interval: median ratio 1.00, max 1.15, this is despite the computed peo not being the interval ordering (used in the interval_sweep). Chordal: 1.56 at k = 50. (heuristics_quality_ratio)

- **The best of peo_greedy and greedy_reduced** is very cheap to compute but outputs a good result on both classes (can be used for general chordal as it can also be interval)

## + DmDS

- **DmDS finds the optimum very early on the tuning instances.** Optimal on 1289/1290
  runs, median time to optimum 0.0001 s after the greedy start. Measured as effective time
  (approximation using greedy_reduced + last improvement), it is faster than the ILP on 1281 of 1289 optimal runs (99.4 %).
  It finds the optimum but the run always lasts the 30 s limit. (dmds_vs_ilp)

- **A cutoff is cheap on the tuning instances but not on large ones.**
  Runs whose result would change:

  | cutoff | 1 s | 2 s | 3 s | 5 s | 10 s |
  |---|---|---|---|---|---|
  | main (1290 runs) | 18 | 8 | 5 | 3 | 2 |
  | dmds_tune (120 runs) | 36 | 21 | 16 | 7 | 1 |

  A 3 s cutoff would use around 10% of the time in the main series. (dmds_cutoff_main, dmds_cutoff_dmds_tune)

- **DmDS is excellent on sparse chordal graphs and fails on large interval graphs.**

dmds_tune series created to test its limit

  | | greedy start gap | iterations / s | optimal runs |
  |---|---|---|---|
  | chordal, deg ≈ 2, n ≤ 10⁵ | 0.1 % | 2.5 million | 45/45 |
  | interval, deg ≈ 20, n ≤ 10⁵ | 15-16 % | 0.3-0.4 million | 30/30 |
  | interval, deg ≈ 100, n = 10⁴ | 24 % | 45 thousand | 15/15 |
  | interval, deg ≈ 100, n = 10⁵ | 26 % | 25 thousand | 0/15 (gap 0.3 %) |
  | interval, deg ≈ 20, n = 10⁶ | 16 % | 130 thousand | 0/15 (gap 0.09 %) |

  Cause of the bad interval performance is probably greedy being bad on interval instances (dmds_tune_table)

## + Measurement notes

- runtime_s measures the solver only. the timer start after parsing.
- peak_mem_mb is the peak of the whole process, including the graph. the heuristics' memory is essentially the graph itself (greedy used in the graph as baseline).

# - Solver Proposals

- interval_sweep is ultra cheap and optimal → run it if the interval set is available. (runtime_all)

- use the smaller solution out of peo_greedy and greedy_reduced as a cheap heuristic, also as the base of dmds (hopefully is helps with big interval instances). can also cause the stop early if the peo_greedy built-in optimality check kicks in. (heuristics_quality_ratio)

- the switch between DP and ILP should happen at ω = 9 (dp_tune)

- increase time limit, add a cutoff that stops it early and scale cutoff with n or density (to be decided after testing) (dmds_cutoff_main, dmds_cutoff_dmds_tune)

- ILP is very good, at least on the tested instance (runtime_all): maybe have the order be DP (ω <= 9) → ILP (medium instances) → dmds (min(peo, greedy_red) base), with no interval set provided.
  - ILP memory usage is around 180 MB at n = 10⁴, m = 0.99M and 450MB at n = 10⁴, m = 2.45M (main suite). to also test when time limit can be the deciding factor on ilp to dmds switch.

- similar choice order for non-chordal, just skip the DP and peo. but maybe ilp is less reliable on non-chordal instances.