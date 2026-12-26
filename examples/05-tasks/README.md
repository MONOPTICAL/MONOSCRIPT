# 05. Distribute work across tasks

Count primes below 200,000 with four workers and two channels.

## Run

```bash
ms run main.ms
```

## Output

```text
primes below 200000: 17984
jobs done: 20
broken task: index 0 out of bounds (len 0)
task sees 4 items, main still has 3
```

## How it works

1. `spawn` starts each worker on a separate OS thread. The `jobs` channel holds up to four starting offsets.
2. Each worker checks a range of 10,000 numbers and sends the count to `done`. It has room for all 20 answers, so the producer can finish sending jobs before reading results.
3. `close(jobs)` lets workers finish after the queue drains. The sum is independent of completion order.
4. `wait` returns a failed task's panic as a result error. The last task appends to a copy of the captured array, leaving the original length at three.

## Try it

Set `WORKERS` to 1 and rerun the program. Both totals should stay the same.

[All examples](../README.md) · [Source](main.ms) · [Tasks and channels](../../LANGUAGE.md#tasks)
