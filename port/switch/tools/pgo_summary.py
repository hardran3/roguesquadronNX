#!/usr/bin/env python3
"""Fills in the object summary of PGO .gcda files merged from the streams.

Adapted from Renut's tools/pgo_summary.py (same project family, GPL-3.0).

The instrumented NRO streams its counts with __gcov_info_to_gcda, which writes every object's OBJECT_SUMMARY as zero
(runs = 0, sum_max = 0). libgcov's own exit dump writes runs = 1 and sum_max = the largest arc count of the program,
and GCC's -fprofile-use derives its hot / never-executed thresholds from them. With zeros every block would count as
hot. This writes runs = <sessions> and sum_max = the largest arc count over every file.

  python pgo_summary.py <profile folder> <sessions>
"""
import os
import struct
import sys

TAG_SUMMARY = 0xA1000000
TAG_ARCS = 0x01A10000
MAGIC = 0x67636461  # 'gcda'


def records(data):
    if len(data) < 16 or struct.unpack_from('<I', data, 0)[0] != MAGIC:
        raise ValueError('not a little-endian gcda file')
    pos = 16
    while pos + 8 <= len(data):
        tag, length = struct.unpack_from('<Ii', data, pos)
        if length < 0:  # counters that are all zero: their count, negated, and no data
            yield tag, pos + 8, 0
            pos += 8
            continue
        yield tag, pos + 8, length
        pos += 8 + length


def main():
    folder, sessions = sys.argv[1], int(sys.argv[2])
    files = [os.path.join(d, f) for d, _, fs in os.walk(folder) for f in fs if f.endswith('.gcda')]
    top = 0
    for path in files:
        with open(path, 'rb') as handle:
            data = handle.read()
        for tag, start, length in records(data):
            if tag == TAG_ARCS:
                for i in range(length // 8):
                    top = max(top, struct.unpack_from('<Q', data, start + 8 * i)[0])
    sum_max = min(top, 0xFFFFFFFF)
    patched = 0
    for path in files:
        with open(path, 'rb') as handle:
            data = bytearray(handle.read())
        for tag, start, length in records(data):
            if tag == TAG_SUMMARY and length >= 8:
                struct.pack_into('<II', data, start, sessions, sum_max)
                patched += 1
                break
        with open(path, 'wb') as handle:
            handle.write(data)
    print(f'{len(files)} .gcda files: summary runs = {sessions}, sum_max = {sum_max} '
          f'(largest arc count {top}); {patched} patched')


if __name__ == '__main__':
    main()
