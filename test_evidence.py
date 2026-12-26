"""Synthetic fixtures exercise the native reader without a model or GUI."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import unittest

BINARY = Path('build/nova-desktop')


def fingerprint(report):
    fields = {k: v for k, v in report.items() if k != 'evidence_id'}
    canonical = json.dumps(fields, sort_keys=True, separators=(',', ':')).encode('ascii')
    report['evidence_id'] = hashlib.sha256(canonical).hexdigest()


def context():
    report = dict(tool='agkor-report', source=dict(digest_scope='file', sha256='a' * 64),
                  findings=[dict(id=key, count=count) for key, count in
                            [('events', 6), ('repeated_failures', 1),
                             ('success_after_failures', 1), ('group_change', 1)]])
    fingerprint(report)
    return dict(tool='ai-context', schema_version=1, trust='untrusted_evidence', reports=[report])


@unittest.skipUnless(BINARY.is_file(), 'make all first')
class ReviewTests(unittest.TestCase):
    def review(self, data, valid=False):
        raw = json.dumps(data).encode() if isinstance(data, dict) else data
        proc = subprocess.run([BINARY, '--review-json'], input=raw, capture_output=True, timeout=5)
        if valid:
            self.assertEqual(proc.returncode, 0, proc.stderr)
            return proc.stdout.decode()
        self.assertEqual(proc.returncode, 1)
        self.assertFalse(proc.stdout)
        self.assertEqual(proc.stderr.strip(), b'Invalid evidence context')

    def test_deduplicates_without_exposing_identifiers(self):
        data = context()
        data['reports'] *= 2
        summary = self.review(data, valid=True)
        self.assertEqual(summary.count('Olay 6'), 1)
        self.assertIn('1 tekrar', summary)
        self.assertNotIn('a' * 64, summary)
        self.assertNotIn(data['reports'][0]['evidence_id'], summary)

    def test_reject_changed_or_inconsistent_counts(self):
        data = context()
        data['reports'][0]['findings'][0]['count'] = 5
        self.review(data)
        for value in (1, -1, True, 1.5, 2**54):
            report = data['reports'][0]
            report['findings'][0]['count'] = value
            fingerprint(report)
            self.review(data)

    def test_reject_free_text_even_with_new_digest(self):
        for field in ('note', 'path', 'model'):
            data = context()
            report = data['reports'][0]
            report[field] = 'secret'
            fingerprint(report)
            self.review(data)
        data = context()
        data['reports'][0]['findings'][0]['id'] = 'secret'
        fingerprint(data['reports'][0])
        self.review(data)

    def test_reject_bad_envelope_and_bounds(self):
        for delta in ({'trust': 'trusted'}, {'schema_version': 2}, {'reports': []},
                      {'reports': context()['reports'] * 101}):
            self.review({**context(), **delta})
        self.review(b' ' * (1024 * 1024 + 1))
        self.review(b'invalid')

    def test_integrity_reference(self):
        data = copy.deepcopy(context())
        item = data['reports'][0]
        item['tool'] = 'integrity'
        item['findings'] = [dict(id='sha256', status='mismatch', expected_sha256='b' * 64)]
        fingerprint(item)
        self.assertIn('uyuşmuyor', self.review(data, valid=True))
        item['findings'][0]['status'] = 'match'
        fingerprint(item)
        self.review(data)

    def compare(self, a, b, valid=True):
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as folder:
            files = [Path(folder) / name for name in ('old.json', 'new.json')]
            for path, doc in zip(files, (a, b)):
                path.write_text(json.dumps(doc))
            proc = subprocess.run([BINARY, '--compare-contexts', *files],
                                  capture_output=True, timeout=5)
            self.assertEqual(proc.returncode, 0 if valid else 1)
            if not valid:
                self.assertFalse(proc.stdout)
            return proc.stdout.decode()

    def test_delta_and_reject_tampering(self):
        old, new = context(), context()
        new['reports'][0]['findings'][0]['count'] = 12
        self.compare(old, new, valid=False)
        fingerprint(new['reports'][0])
        result = self.compare(old, new)
        self.assertIn('6 → 12   (+6)', result)
        self.assertNotIn('a' * 64, result)
        self.assertIn('12 → 6   (-6)', self.compare(new, old))

    def test_delta_does_not_invent_pairs(self):
        a, b = context(), context()
        b['reports'] *= 2
        self.assertIn('Aynı', self.compare(a, b))
        extra = context()['reports'][0]
        extra['source']['sha256'] = 'b' * 64
        fingerprint(extra)
        b['reports'].append(extra)
        self.assertIn('eşleşme belirsiz', self.compare(a, b))
        self.assertIn('Kaynak özeti değişti', self.compare(a, dict(b, reports=[extra])))

    def test_missing_evidence_and_empty_stdin(self):
        from tempfile import TemporaryDirectory
        self.review(b'')
        with TemporaryDirectory() as folder:
            valid = Path(folder) / 'valid.json'
            missing = Path(folder) / 'missing.json'
            valid.write_text(json.dumps(context()))
            for args in (
                ['--review-file', missing],
                ['--compare-contexts', missing, valid],
                ['--compare-contexts', valid, missing],
            ):
                proc = subprocess.run([BINARY, *args], capture_output=True, timeout=5)
                self.assertEqual(proc.returncode, 1)
                self.assertEqual(proc.stdout, b'')
