# SPDX-License-Identifier: CC0-1.0
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

import yaml


ROOT = Path(__file__).resolve().parents[2]
WORKFLOW = yaml.safe_load((ROOT / ".github/workflows/release.yml").read_text())


class ReleaseWorkflowTest(unittest.TestCase):
    def test_release_checks_out_the_merged_main_commit(self):
        self.assertEqual(WORKFLOW.get("on", WORKFLOW.get(True)),
                         {"pull_request_target": {"branches": ["main"], "types": ["closed"]}})
        package = WORKFLOW["jobs"]["package"]
        self.assertIn("github.event.pull_request.merged == true", package["if"])
        self.assertEqual(package["steps"][0]["with"]["ref"], "${{ github.event.pull_request.merge_commit_sha }}")
        self.assertEqual(package["permissions"], {"contents": "read"})
        publish = WORKFLOW["jobs"]["publish"]
        self.assertEqual(publish["permissions"], {"contents": "write"})
        self.assertEqual(publish["needs"], "package")
        self.assertFalse(any("checkout" in step.get("uses", "") for step in publish["steps"]))

    @unittest.skipUnless(shutil.which("bash") and shutil.which("date"), "requires runner command line tools")
    def test_date_is_the_merge_date_in_japan(self):
        steps = WORKFLOW["jobs"]["package"]["steps"]
        script = next(step["run"] for step in steps if step.get("id") == "release")
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "output"
            commit = "a" * 40
            env = dict(os.environ, GITHUB_OUTPUT=str(output), MERGE_COMMIT=commit,
                       MERGED_AT="2026-12-04T15:00:00Z")
            git_stub = "git() { printf '%s\\n' \"$MERGE_COMMIT\"; }\n"
            subprocess.run(["bash", "-c", git_stub + script], env=env, check=True, timeout=15)
            self.assertEqual(output.read_text(), f"tag=20261205\ncommit={commit}\n")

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
