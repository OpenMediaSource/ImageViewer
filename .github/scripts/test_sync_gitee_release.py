import importlib.util
import unittest
from pathlib import Path

MODULE_PATH = Path(__file__).with_name("sync_gitee_release.py")
SPEC = importlib.util.spec_from_file_location("sync_gitee_release", MODULE_PATH)
sync = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(sync)

MB = 1024 * 1024
BINARY = "ImageViewer-win64-portable.zip"
CHECKSUM = "SHA256SUMS.txt"


def make_release(release_id, tag, files):
    return {
        "id": release_id,
        "tag_name": tag,
        "name": tag,
        "created_at": "2026-01-01T00:00:00+08:00",
        "attachments": [
            {"id": release_id * 100 + index, "name": name, "size": size}
            for index, (name, size) in enumerate(files)
        ],
    }


class PlanPruneTests(unittest.TestCase):
    def test_current_release_is_never_pruned_during_backfill(self):
        releases = [
            make_release(100, "v1.0.0", [(BINARY, 150 * MB), (CHECKSUM, 1024)])
        ]
        for minor in range(1, 6):
            releases.append(make_release(
                100 + minor,
                "v1.{}.0".format(minor),
                [(BINARY, 150 * MB), (CHECKSUM, 1024)],
            ))

        plan, remaining = sync.plan_prune(
            releases,
            100,
            {BINARY: 150 * MB, CHECKSUM: 1024},
            keep=5,
            max_bytes=10_000 * MB,
            enforce_keep=True,
        )

        self.assertEqual(plan, [])
        self.assertEqual(remaining, 6 * (150 * MB + 1024))

    def test_oldest_release_beyond_keep_is_pruned_first(self):
        releases = [
            make_release(100 + minor, "v1.{}.0".format(minor), [(BINARY, 150 * MB)])
            for minor in range(0, 7)
        ]
        current = releases[-1]

        plan, remaining = sync.plan_prune(
            releases,
            current["id"],
            {BINARY: 150 * MB},
            keep=5,
            max_bytes=10_000 * MB,
            enforce_keep=True,
        )

        self.assertEqual([rel["tag_name"] for rel, _ in plan], ["v1.0.0", "v1.1.0"])
        self.assertEqual(remaining, 5 * 150 * MB)

    def test_version_sort_is_numeric(self):
        releases = [
            make_release(1, "v1.9.0", [(BINARY, 10 * MB)]),
            make_release(2, "v1.10.0", [(BINARY, 10 * MB)]),
            make_release(3, "v1.2.0", [(BINARY, 10 * MB)]),
        ]

        plan, _ = sync.plan_prune(
            releases,
            2,
            {BINARY: 10 * MB},
            keep=1,
            max_bytes=10_000 * MB,
            enforce_keep=True,
        )

        self.assertEqual([rel["tag_name"] for rel, _ in plan], ["v1.2.0", "v1.9.0"])

    def test_quota_prunes_before_upload_until_projected_size_fits(self):
        releases = [
            make_release(100 + minor, "v1.{}.0".format(minor), [(BINARY, 300 * MB)])
            for minor in range(1, 6)
        ]

        plan, remaining = sync.plan_prune(
            releases,
            0,
            {BINARY: 200 * MB},
            keep=5,
            max_bytes=1000 * MB,
            enforce_keep=False,
        )

        self.assertEqual(
            [rel["tag_name"] for rel, _ in plan],
            ["v1.1.0", "v1.2.0", "v1.3.0"],
        )
        self.assertLessEqual(remaining, 1000 * MB)
        self.assertEqual(remaining, 800 * MB)

    def test_capacity_cleanup_does_not_delete_current(self):
        releases = [
            make_release(100, "v1.0.0", [(BINARY, 500 * MB)]),
            make_release(101, "v1.1.0", [(BINARY, 600 * MB)]),
        ]

        plan, remaining = sync.plan_prune(
            releases,
            100,
            {BINARY: 500 * MB},
            keep=5,
            max_bytes=1050 * MB,
            enforce_keep=False,
        )

        self.assertEqual([rel["tag_name"] for rel, _ in plan], ["v1.1.0"])
        self.assertEqual(remaining, 500 * MB)

    def test_current_attachments_are_not_counted_twice(self):
        releases = [
            make_release(100, "v1.0.0", [(BINARY, 150 * MB), (CHECKSUM, 1024)]),
        ]

        plan, remaining = sync.plan_prune(
            releases,
            100,
            {BINARY: 200 * MB, CHECKSUM: 2048},
            keep=5,
            max_bytes=1000 * MB,
            enforce_keep=True,
        )

        self.assertEqual(plan, [])
        self.assertEqual(remaining, 200 * MB + 2048)

    def test_impossible_budget_reports_remaining_over_limit(self):
        releases = [make_release(100, "v1.0.0", [(BINARY, 500 * MB)])]

        plan, remaining = sync.plan_prune(
            releases,
            100,
            {BINARY: 500 * MB},
            keep=5,
            max_bytes=400 * MB,
            enforce_keep=True,
        )

        self.assertEqual(plan, [])
        self.assertGreater(remaining, 400 * MB)


if __name__ == "__main__":
    unittest.main()
