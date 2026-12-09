#!/usr/bin/env python3
"""Measure optional stages on the exact saved benchmark corpus and survivor sets."""
import argparse
import hashlib
import json
import pathlib
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--report', type=pathlib.Path, required=True)
p.add_argument('--dictionary', type=pathlib.Path, required=True)
p.add_argument('--binary', type=pathlib.Path, required=True)
p.add_argument('--control-binary', type=pathlib.Path, required=True)
p.add_argument('--repeats', type=int, default=3)
p.add_argument('--output', type=pathlib.Path, required=True)
a = p.parse_args()
report = json.loads(a.report.read_text())
variants = {v['name']: v for v in report['variants']}
threshold = report['threshold']
all_indices = list(range(len(report['samples'])))

def run(binary, command, indices, window=4, force=False):
    options = ['--method', 'patterns', '--window', str(window), '--stdin']
    if force:
        options.append('--force')
    if command == 'bench-bound':
        options += ['--repeat', str(a.repeats), '--threshold', str(threshold)]
    result = subprocess.run([str(binary.resolve()), command, str(a.dictionary.resolve()), *options],
        input=''.join(report['samples'][i]['pattern'] + '\n' for i in indices),
        text=True, capture_output=True, check=True)
    if command == 'bound':
        return [int(line.rsplit(' ', 1)[1]) for line in result.stdout.splitlines()]
    return json.loads(result.stdout)

control = run(a.control_binary, 'bound', all_indices)
assert control == variants['inventory']['bounds'], 'Control must exactly reproduce inventory bounds'
control_time = run(a.control_binary, 'bench-bound', all_indices)
assert control_time['checksum'] == a.repeats * sum(control)
output = {
    'source_report_sha256': hashlib.sha256(a.report.read_bytes()).hexdigest(),
    'binary_sha256': hashlib.sha256(a.binary.read_bytes()).hexdigest(),
    'control_binary_sha256': hashlib.sha256(a.control_binary.read_bytes()).hexdigest(),
    'dictionary_sha256': hashlib.sha256(a.dictionary.read_bytes()).hexdigest(),
    'control_equal_to_inventory': True,
    'control_timing': control_time,
    'stages': [],
}
a.output.write_text(json.dumps(output, indent=2) + '\n')
print(json.dumps({'control_timing': control_time}), flush=True)
for baseline, candidate in [
    ('inventory', 'patterns-4'),
    ('patterns-4', 'patterns-5'),
    ('patterns-5', 'patterns-6'),
    ('patterns-4', 'patterns-4-forced'),
    ('patterns-5', 'patterns-5-forced'),
    ('patterns-6', 'patterns-6-forced'),
]:
    indices = [i for i, v in enumerate(variants[baseline]['bounds']) if v > threshold]
    expected = [variants[candidate]['bounds'][i] for i in indices]
    extra = sum(v <= threshold for v in expected)
    window = int(candidate.split('-')[1])
    timing = run(a.binary, 'bench-bound', indices, window, candidate.endswith('forced'))
    assert timing['checksum'] == a.repeats * sum(expected)
    assert timing['pruned'] == a.repeats * extra
    stage = {'baseline': baseline, 'candidate': candidate, 'survivors': len(indices),
        'additional_pruned': extra, 'timing': timing,
        'ms_per_additional_prune': 1000 * timing['seconds'] / (a.repeats * extra) if extra else None}
    output['stages'].append(stage)
    a.output.write_text(json.dumps(output, indent=2) + '\n')
    print(json.dumps(stage), flush=True)
