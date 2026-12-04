#!/usr/bin/env python3
"""Analyze the four normal moves in the documented Wokwi v0.6 experiment.
Usage: python3 analyze_timing.py 'wokwi-logic (2).vcd'
Requires only Python 3 standard library. Optional --plot requires matplotlib.
"""
import argparse
import csv
import re
import statistics as stats
from pathlib import Path


def read_pulses(path):
    """Return (rising time in ns, HIGH width in ns, DIR) for each complete pulse."""
    source = path.read_text()
    scale = re.search(r'\$timescale\s+(\d+)\s*(s|ms|us|ns|ps)\s+\$end', source)
    if not scale:
        raise ValueError('Missing or unsupported VCD timescale')
    factor = int(scale[1]) * {'s': 1e9, 'ms': 1e6, 'us': 1e3, 'ns': 1, 'ps': .001}[scale[2]]
    pins = {name: symbol for symbol, name in re.findall(r'\$var\s+wire\s+1\s+(\S+)\s+(\S+)\s+\$end', source)}
    step, direction = pins['D0'], pins['D1']
    time = 0
    levels = {}
    rise = None
    pulses = []
    for line in source.split('$enddefinitions $end', 1)[1].splitlines():
        line = line.strip()
        if line.startswith('#'):
            time = int(line[1:]) * factor
        elif line and line[0] in '01' and line[1:] in (step, direction):
            level, pin = int(line[0]), line[1:]
            old = levels.get(pin)
            levels[pin] = level
            if pin == step and old == 0 and level == 1:
                rise = (time, levels.get(direction))
            elif pin == step and old == 1 and level == 0 and rise is not None:
                pulses.append((rise[0], time - rise[0], rise[1]))
                rise = None
    if rise is not None:
        raise ValueError('Recording ended during a STEP pulse')
    return pulses


def split_moves(pulses, gap_ns=100_000_000):
    """Start a segment when direction changes or idle gap exceeds 100 ms."""
    groups = []
    for pulse in pulses:
        if not groups or pulse[2] != groups[-1][-1][2] or pulse[0] - groups[-1][-1][0] > gap_ns:
            groups.append([])
        groups[-1].append(pulse)
    return groups


def analyze(group, target):
    periods = [(b[0] - a[0]) / 1000 for a, b in zip(group, group[1:])]
    widths = [p[1] / 1000 for p in group]
    mean = stats.mean(periods)
    expected = 1e6 / target
    return dict(target_steps_per_s=target, DIR=group[0][2], pulse_count=len(group),
                mean_period_us=mean, std_period_us_population=stats.pstdev(periods),
                min_period_us=min(periods), max_period_us=max(periods),
                peak_to_peak_jitter_us=max(periods) - min(periods),
                mean_period_error_percent=100 * (mean - expected) / expected,
                measured_steps_per_s=1e6 / mean, min_high_us=min(widths),
                max_high_us=max(widths), mean_high_us=stats.mean(widths))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('vcd', type=Path)
    parser.add_argument('--output', type=Path, default=Path('timing_results.csv'))
    parser.add_argument('--plot', action='store_true')
    args = parser.parse_args()
    groups = split_moves(read_pulses(args.vcd))
    print('Segment | DIR | pulses | start (s)')
    for i, g in enumerate(groups, 1):
        print(f'{i:7} | {g[0][2]:3} | {len(g):6} | {g[0][0]/1e9:.6f}')
    # This experiment has 3 homing segments, then 4 commanded moves.
    # Fail clearly rather than silently assigning speeds to a different run.
    if len(groups) != 7 or [g[0][2] for g in groups] != [0, 1, 0, 1, 1, 1, 0]:
        raise ValueError('Unexpected segment sequence; inspect the recording and experiment commands')
    moves = groups[3:]
    if any(len(g) < 2 for g in moves):
        raise ValueError('Need at least two pulses per move')
    targets = [100, 200, 400, 400]
    rows = [analyze(g, target) for g, target in zip(moves, targets)]
    with args.output.open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print('\nTarget | pulses | mean period (us) | error (%) | jitter p-p (us) | pulse count test')
    for r in rows:
        print(f"{r['target_steps_per_s']:6} | {r['pulse_count']:6} | {r['mean_period_us']:16.4f} | {r['mean_period_error_percent']:+.4f} | {r['peak_to_peak_jitter_us']:15.3f} | {'PASS' if r['pulse_count']==200 else 'FAIL'}")
    print(f'\nSaved {args.output}')
    if args.plot:
        import matplotlib.pyplot as plt
        for i, (g, target) in enumerate(zip(moves, targets), 1):
            errors = [(b[0]-a[0])/1000 - 1e6/target for a,b in zip(g,g[1:])]
            plt.plot(range(1,len(errors)+1), errors, label=f'{target} steps/s, DIR={g[0][2]}')
        plt.xlabel('Pulse interval index')
        plt.ylabel('Period deviation (µs)')
        plt.legend()
        plt.grid(alpha=.25)
        plt.tight_layout()
        plt.savefig(args.output.with_suffix('.png'), dpi=180)
        plt.close()


if __name__ == '__main__':
    main()
