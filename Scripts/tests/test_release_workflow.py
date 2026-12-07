# SPDX-License-Identifier: CC0-1.0
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import yaml

from Scripts import package_revised_libraries


ROOT = Path(__file__).resolve().parents[2]
WORKFLOW = yaml.safe_load((ROOT / ".github/workflows/release.yml").read_text())


class ReleaseWorkflowTest(unittest.TestCase):
    def test_pull_requests_validate_the_same_archives_as_release(self):
        verify = yaml.safe_load((ROOT / ".github/workflows/verify.yml").read_text())
        steps = verify["jobs"]["generated"]["steps"]
        command = next(step["run"] for step in steps if "Scripts/package_release.py" in step.get("run", ""))
        release_step = next(step for step in WORKFLOW["jobs"]["package"]["steps"]
                            if "Scripts/package_release.py" in step.get("run", ""))
        self.assertIn(command, release_step["run"].splitlines())

    def test_package_checks_for_unregistered_and_missing_examples(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            examples = root / "Examples"
            examples.mkdir()
            (examples / "new_example.cpp").touch()
            with patch.object(package_revised_libraries, "LIBRARIES", {"old_example.cpp": "Math/Old.cpp"}):
                with self.assertRaisesRegex(ValueError, r"unregistered=\['new_example.cpp'\] missing=\['old_example.cpp'\]"):
                    package_revised_libraries.check_package_examples(root)

    def test_release_checks_out_the_merged_main_commit(self):
        events = WORKFLOW.get("on", WORKFLOW.get(True))
        self.assertEqual(set(events), {"push", "workflow_dispatch"})
        self.assertEqual(events["push"], {"branches": ["main"]})
        self.assertTrue(events["workflow_dispatch"]["inputs"]["pull_request"]["required"])
        package = WORKFLOW["jobs"]["package"]
        self.assertIn("github.ref == 'refs/heads/main'", package["if"])
        checkout = next(step for step in package["steps"] if step.get("uses", "").startswith("actions/checkout@"))
        self.assertEqual(checkout["with"]["ref"], "${{ steps.release.outputs.commit }}")
        self.assertEqual(package["permissions"], {"contents": "read", "pull-requests": "read"})
        publish = WORKFLOW["jobs"]["publish"]
        self.assertEqual(publish["permissions"], {"contents": "write"})
        self.assertEqual(publish["needs"], "package")
        self.assertEqual(publish["if"], "needs.package.outputs.commit != ''")
        self.assertFalse(any("checkout" in step.get("uses", "") for step in publish["steps"]))

    @unittest.skipUnless(all(shutil.which(s) for s in ("bash", "jq", "date")), "requires runner command line tools")
    def test_release_selection_uses_the_merged_main_commit_and_date(self):
        steps = WORKFLOW["jobs"]["package"]["steps"]
        script = next(step["run"] for step in steps if step.get("id") == "release")
        repo = "example/library"
        commit = "a" * 40
        newer = "b" * 40
        merged = {
            "state": "closed",
            "base": {"ref": "main", "repo": {"full_name": repo}},
            "merge_commit_sha": commit,
            "merged_at": "2026-12-04T15:00:00Z",
        }
        unrelated = dict(merged, merge_commit_sha=newer)
        foreign = dict(merged, base={"ref": "main", "repo": {"full_name": "another/library"}})
        open_pr = dict(merged, state="open", merged_at=None)
        scenarios = [
            ("matching push", "push", commit, [[unrelated, foreign, open_pr], [merged]], merged, commit, 0, True),
            ("direct push", "push", commit, [[unrelated, foreign, open_pr]], merged, commit, 0, False),
            ("manual retry", "workflow_dispatch", newer, [], merged, commit, 0, True),
            ("unreachable merge", "workflow_dispatch", newer, [], merged, newer, 1, False),
            ("open pull request", "workflow_dispatch", newer, [], open_pr, commit, 1, False),
        ]
        shell_stubs = """\
sleep() { :; }
gh() {
  case "$*" in
    "api --paginate repos/$GITHUB_REPOSITORY/commits/$GITHUB_SHA/pulls?per_page=100")
      printf '%s\\n' "$TEST_PULLS" ;;
    "api repos/$GITHUB_REPOSITORY/pulls/6")
      printf '%s\\n' "$TEST_PULL" ;;
    "api repos/$GITHUB_REPOSITORY/compare/$TEST_COMMIT...$GITHUB_SHA")
      printf '%s\\n' "$TEST_COMPARE" ;;
    *) exit 2 ;;
  esac
}
"""
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "output"
            for name, event, sha, pulls, pull, merge_base, status, selects_commit in scenarios:
                with self.subTest(name=name):
                    output.write_text("")
                    env = dict(os.environ, GITHUB_OUTPUT=str(output), GITHUB_REF="refs/heads/main",
                               GITHUB_SHA=sha, GITHUB_REPOSITORY=repo, GITHUB_EVENT_NAME=event, PULL_REQUEST="6",
                               TEST_PULLS="\n".join(json.dumps(page) for page in pulls),
                               TEST_PULL=json.dumps(pull), TEST_COMMIT=commit,
                               TEST_COMPARE=json.dumps({"merge_base_commit": {"sha": merge_base}}))
                    result = subprocess.run(["bash", "-c", shell_stubs + script], env=env,
                                            capture_output=True, text=True, timeout=15)
                    self.assertEqual(result.returncode, status, result.stdout + result.stderr)
                    self.assertEqual(output.read_text(), f"tag=20261205\ncommit={commit}\n" if selects_commit else "")

    @unittest.skipUnless(all(shutil.which(s) for s in ("bash", "jq", "sha256sum")), "requires runner command line tools")
    def test_publication_handles_new_release_retry_and_same_day_collision(self):
        script = WORKFLOW["jobs"]["publish"]["steps"][-1]["run"]
        commit = "a" * 40
        comparisons = {
            "new": (0, ["create", "upload", "tag-create", "edit"]),
            "draft-created-tag": (0, ["create", "upload", "edit"]),
            "retry": (0, ["upload", "tag-create", "edit"]),
            "published": (0, []),
            "collision": (0, []),
            "unrelated-draft": (1, []),
            "api-error": (1, []),
        }
        with tempfile.TemporaryDirectory() as directory:
            folder = Path(directory)
            assets = folder / "distribution"
            assets.mkdir()
            entries = []
            for i in range(9):
                name = f"sirkit-cpp-library-test-{i}.zip"
                data = str(i).encode()
                (assets / name).write_bytes(data)
                entries.append(f"{hashlib.sha256(data).hexdigest()}  {name}\n")
            (assets / "SHA256SUMS").write_text("".join(entries))
            gh = folder / "gh"
            gh.write_text("""#!/usr/bin/env bash
case "$1 $2" in
  "api repos/example/library/git/matching-refs/tags/20261205")
    case "$SCENARIO" in
      collision|published) echo 'refs/tags/20261205';;
      draft-created-tag) if [[ -f "$CALLS" ]]; then echo 'refs/tags/20261205'; fi;;
      api-error) exit 1;;
    esac
    ;;
  "api repos/example/library/commits/tags/20261205")
    if [[ "$SCENARIO" == collision ]]; then printf '%040d\\n' 0; else echo "$RELEASE_COMMIT"; fi
    ;;
  "release view")
    case "$SCENARIO" in
      new|draft-created-tag) exit 1;;
      published) echo '{"isDraft":false}';;
      unrelated-draft) echo '{"isDraft":true,"body":"Other draft"}';;
      retry)
        jq -n --arg sha "$RELEASE_COMMIT" \\
          '{isDraft:true,targetCommitish:$sha,body:("<!-- sirkit-release: "+$sha+" -->")}' ;;
    esac
    ;;
  "api repos/example/library/git/refs")
    [[ "$3 $4 $5 $6" == "-f ref=refs/tags/20261205 -f sha=$RELEASE_COMMIT" ]] || exit 2
    echo tag-create >> "$CALLS"
    ;;
  "release create"|"release upload"|"release edit")
    echo "$2" >> "$CALLS"
    ;;
  *) exit 2;;
esac
""")
            gh.chmod(0o755)
            for scenario, (exit_code, expected) in comparisons.items():
                with self.subTest(scenario=scenario):
                    calls = folder / scenario
                    env = dict(os.environ, PATH=f"{folder}{os.pathsep}{os.environ['PATH']}",
                               SCENARIO=scenario, CALLS=str(calls), RUNNER_TEMP=directory,
                               GH_REPO="example/library", RELEASE_TAG="20261205", RELEASE_COMMIT=commit)
                    result = subprocess.run(["bash", "-c", script], env=env, capture_output=True, text=True, timeout=15)
                    self.assertEqual(result.returncode, exit_code, result.stdout + result.stderr)
                    self.assertEqual(calls.read_text().splitlines() if calls.exists() else [], expected)


if __name__ == "__main__":
    unittest.main()
