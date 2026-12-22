#!/usr/bin/env python

# Loom: a proof-of-concept virtual machine for SPMD execution
# Copyright (C) 2026 Roman Saldygashev (sldg.roman@gmail.com)

# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.

# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.

# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

import argparse
import datetime as dt
import logging
import os

from enum import StrEnum
from dataclasses import dataclass, asdict
from functools import reduce
from pathlib import Path

orig_methods = ['reference',
                'scalar',
                'simd',
                'predicated',
                'hybrid-stream',
                'hybrid-full-range']

simd_suite=('SIMD', ('fp_mix', 'int_mix', 'threefry'))

pt1_suite=('Path-tracer v1',
           ('pt_const_b1_t0.0001_d2',
            'pt_const_b1_t0.0001_d20',
            'pt_const_b1_t0.0001_d5',
            'pt_const_b1_t0.0005_d2',
            'pt_const_b1_t0.0005_d20',
            'pt_const_b1_t0.0005_d5',
            'pt_const_b1_t0.001_d2',
            'pt_const_b1_t0.001_d20',
            'pt_const_b1_t0.001_d5',
            'pt_const_b20_t0.0001_d2',
            'pt_const_b20_t0.0001_d20',
            'pt_const_b20_t0.0001_d5',
            'pt_const_b20_t0.0005_d2',
            'pt_const_b20_t0.0005_d20',
            'pt_const_b20_t0.0005_d5',
            'pt_const_b20_t0.001_d2',
            'pt_const_b20_t0.001_d20',
            'pt_const_b20_t0.001_d5',
            'pt_const_b5_t0.0001_d2',
            'pt_const_b5_t0.0001_d20',
            'pt_const_b5_t0.0001_d5',
            'pt_const_b5_t0.0005_d2',
            'pt_const_b5_t0.0005_d20',
            'pt_const_b5_t0.0005_d5',
            'pt_const_b5_t0.001_d2',
            'pt_const_b5_t0.001_d20',
            'pt_const_b5_t0.001_d5'))

pt2_suite=('Path-tracer v2',
           ('pt2_const_b1_t0.0001_d2',
            'pt2_const_b1_t0.0001_d20',
            'pt2_const_b1_t0.0001_d5',
            'pt2_const_b1_t0.0005_d2',
            'pt2_const_b1_t0.0005_d20',
            'pt2_const_b1_t0.0005_d5',
            'pt2_const_b1_t0.001_d2',
            'pt2_const_b1_t0.001_d20',
            'pt2_const_b1_t0.001_d5',
            'pt2_const_b20_t0.0001_d2',
            'pt2_const_b20_t0.0001_d20',
            'pt2_const_b20_t0.0001_d5',
            'pt2_const_b20_t0.0005_d2',
            'pt2_const_b20_t0.0005_d20',
            'pt2_const_b20_t0.0005_d5',
            'pt2_const_b20_t0.001_d2',
            'pt2_const_b20_t0.001_d20',
            'pt2_const_b20_t0.001_d5',
            'pt2_const_b5_t0.0001_d2',
            'pt2_const_b5_t0.0001_d20',
            'pt2_const_b5_t0.0001_d5',
            'pt2_const_b5_t0.0005_d2',
            'pt2_const_b5_t0.0005_d20',
            'pt2_const_b5_t0.0005_d5',
            'pt2_const_b5_t0.001_d2',
            'pt2_const_b5_t0.001_d20',
            'pt2_const_b5_t0.001_d5'))


def get_last_line(p) -> str:
    with p.open('rb') as f:
        f.seek(-2, os.SEEK_END)
        while f.read(1) != b"\n":
            f.seek(-2, os.SEEK_CUR)

        return f.readline().decode('utf-8').rstrip('\r\n')

def sm_prep(s) -> str:
    return s.replace('-', '_').upper()

Method = StrEnum('Method', [sm_prep(s) for s in orig_methods])

logger = logging.getLogger(__name__)

@dataclass(frozen=True)
class BenchmarkID:
    method: Method
    type: str = None
    sample_size: int = None
    ts: bool = False
    tbd: bool = True
    UTR: float = None
    stream_size: int = None

@dataclass(frozen=True)
class Record:
    date: dt.datetime
    hash: str
    compiler: str
    fast_math: bool
    cpu: str
    simd: str
    id: BenchmarkID
    time: float

def parse_bool(s) -> bool:
    return s == 'true'

def get_prop(s, prop, parser):
    l = s.split(':')
    if len(l) != 2:
        return None

    p, v = l
    if p != prop:
        return None

    return parser(v)

def parse_attrs(strings, p):
    return next((v for v in map(p, strings) if v is not None), None)

def make_bid(l) -> BenchmarkID:
    ss = l.split(';')
    tail = ss[1:]
    extract_prop = lambda prop, parser: parse_attrs(tail, lambda s: get_prop(s, prop, parser))

    return BenchmarkID(method=Method[sm_prep(ss[0])],
                       type=extract_prop('value_type', lambda x: x),
                       sample_size=extract_prop('sample_size', int),
                       ts=extract_prop('ts', parse_bool),
                       tbd=extract_prop('tbd', parse_bool),
                       UTR=extract_prop('UTR', lambda s: float(s[:-1]) / 100.0),
                       stream_size=extract_prop('stream_size', int))

def parse_record(line: str) -> Record:
    vals = line.split(',')
    return Record(date=dt.datetime.strptime(vals[0], "%Y-%m-%dT%H:%M:%S%z"),
                  hash=vals[1],
                  compiler=vals[2],
                  fast_math=vals[3].split(':')[1] == "true",
                  cpu=vals[4],
                  simd=vals[5],
                  id=make_bid(vals[6]),
                  time=float(vals[7]))

def get_records(p, k):
    logger.debug("working with %s", p)
    with p.open() as f:
        return list(filter(k, (parse_record(l) for l in f)))

def get_top_simd(records):
    unique_simds = list(set(r.simd for r in records))

    if len(unique_simds) == 1:
        return unique_simds[0]

    for u in unique_simds:
        if u.startswith('avx512'):
            return u
        elif u.startswith('avx2'):
            return u
        elif u.startswith('avx'):
            return u
        else:
            return u

def get_unique_types(records):
    return

def avg_of(bid: BenchmarkID, records):
    sl = [r.time for r in filter(lambda r: r.id == bid, records)]
    return sum(sl) / len(sl)

def best_of_methods(bids, records):
    return ((bid, avg_of(bid, records)) for bid in bids)

def speedup_ratio(records, num_pred, div_pred):
    ubids = set(r.id for r in records)
    g = lambda f: min(best_of_methods(filter(f, ubids), records), key=lambda x: x[1])
    nbid, nval = g(num_pred)
    dbid, dval = g(div_pred)
    pval = avg_of(nbid, records)
    ratio = pval / dval
    return ratio, dbid

def hybrid_to_predicated_speedup(records):
    return speedup_ratio(records,
                         lambda bid: bid.method == Method.PREDICATED,
                         lambda bid: bid.method in (Method.HYBRID_STREAM, Method.HYBRID_FULL_RANGE))

def simd_to_scalar_speedup(records):
    top_simd = get_top_simd(records)
    latest_sample_size = records[-1].id.sample_size
    return speedup_ratio(list(filter(lambda r: r.id.sample_size == latest_sample_size, records)),
                         lambda bid: bid.method in (Method.SCALAR, Method.REFERENCE),
                         lambda bid: bid.method in (Method.PREDICATED, Method.SIMD))

def decode_pt(s):
    _, __, b, t, d = s.split('_')
    blur = int(b[1:])
    threshold = float(t[1:])
    depth = int(d[1:])
    return blur, threshold, depth

def pt_h2p_report(k, suite, log_dir, details=0):
    suite_name, benchmarks = suite
    xs1 = ((hybrid_to_predicated_speedup(get_records(x[1], k)), decode_pt(x[0])) for x in
          filter(lambda x: x[1].exists(),
                 ((n, Path(log_dir, n + '.csv')) for n in benchmarks)))

    xs = [(x[0][0], (x[1], asdict(x[0][1]))) for x in xs1]
    xs.sort(key=lambda v: v[0])

    vs, ns = zip(*xs)

    l = len(vs)
    max_speedup, best = xs[-1]
    min_speedup, worst = xs[0]
    avg_speedup = sum(vs) / l

    if details == 0:
        return avg_speedup

    print("## Hybrid to predicated ratio statistics for {} benchmark suite\n".format(suite_name))

    print("Average speedup: {0:.2f}x\n".format(avg_speedup))

    # BRP - block-local register allocation
    header = """| Case   | Speedup  | Blur | Threshold | Depth | Method            | Stream Size | TE   | BRP  | UTR |
|:------:|---------:|:----:|:---------:|:-----:|:-----------------:|:-----------:|:----:|:----:|:---:|"""

    make_row = lambda c, ratio, pt_conf, pt_bid: "| {case:^6} | {0:>7.2f}x | {1:^4} | {2:^9} | {3:^5} | {method:^17} | {stream_size:^11} | {tbd} | {ts} | {UTR:>3.0%} |".format(ratio, *pt_conf, **{k: ("N/A" if v is None else v) for k, v in pt_bid.items()}, case=c)

    print(header)
    print(make_row("best", max_speedup, best[0], best[1]))
    print(make_row("worst", min_speedup, worst[0], worst[1]))

    if details > 1:
        print("\n### Details\n")
        print(header)
        for i, (x, y) in enumerate(xs[::-1], 1):
            print(make_row(i, x, y[0], y[1]))

    print("\n\n")

    return avg_speedup

def format_conf(rec):
    return """# Configuration

Repo hash: {hash}

Compiler: {compiler}

Fash-math: {fast_math}

CPU: {cpu}

SIMD: {simd}
""".format(**asdict(rec))

def report_pt_conf(d, rev_k, args):
    if args.details:
        print(format_conf(get_records(Path(d, pt1_suite[1][0] + '.csv'), rev_k)[0]))

    return pt_h2p_report(rev_k, pt1_suite, d, args.details), pt_h2p_report(rev_k, pt2_suite, d, args.details)

def report_simd(d, rev_k, args):
    if args.details:
        print(format_conf(get_records(Path(d, simd_suite[1][0] + '.csv'), rev_k)[0]))

    ret = {}
    for bm in simd_suite[1]:
        all_records = get_records(Path(d, bm + '.csv'), rev_k)
        for t in sorted(list(set(r.id.type for r in all_records))):
            type_records = list(filter(lambda r: r.id.type == t, all_records))
            val = simd_to_scalar_speedup(type_records)[0]
            ret["{}:{}".format(bm, t)] = val
            if args.details:
                print("{}:{} {:0.2f}x".format(bm, t, val))

    return ret


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('path', help='path to directory with benchmarks logs', type=Path)
    parser.add_argument('--hash', help='git repo hash to show stats for', default='')
    parser.add_argument('-v', '--verbose', help='verbose logging', action='store_true')
    parser.add_argument('-d', '--details', help='print all results', type=int, default=0)
    parser.add_argument('-s', '--simd', help='SIMD throughput only', action='store_true')
    parser.add_argument('-g', '--simd-gap', help='report SIMD gap results only', action='store_true')
    args = parser.parse_args()

    logging.basicConfig(level=logging.INFO)

    if (args.verbose):
        logger.setLevel(logging.DEBUG)

    d = args.path
    d.absolute()

    if not (d.is_dir() and d.exists()):
        logger.fatal("%s is not a directory or does not exist", d)
        exit(1)

    rev = args.hash

    # get latest revision hash
    if not rev:
        # last changed file file
        lf = max((p for p in d.rglob("*.csv") if p.is_file()), key=lambda p: p.stat().st_mtime, default=None)

        if not lf:
            logger.fatal("%s does not contain any files", d)
            exit(2)

        rev = parse_record(get_last_line(lf)).hash

    rev_k = lambda r: r.hash == rev

    try:
        if list(d.glob("*.csv")):
            if args.simd:
                report_simd(d, rev_k, args)
            else:
                report_pt_conf(d, rev_k, args)
        else:
            for sd in filter(lambda dd: dd.is_dir() and len(dd.name) == 10, d.glob("*")):
                if args.simd:
                    report_simd(d, rev_k, args)
                else:
                    report_pt_conf(sd, rev_k, args)
    except StopIteration:
        logger.error("The revision %s is not present for some benchmarks. Run all benchmarks or set hash explicityl", rev)

if __name__ == '__main__':
    main()
