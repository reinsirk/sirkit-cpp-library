# SPDX-License-Identifier: CC0-1.0
from copy import deepcopy
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

import yaml

ROOT = Path(__file__).resolve().parents[2]


def workflow(name):
    return yaml.safe_load((ROOT / ".github/workflows" / name).read_text())


def events(value):
    # PyYAMLのYAML1.1ではonがboolとして読まれる。Actionsのキー自体はon。
    return value.get("on", value.get(True))


def python_block(script, marker):
    beginning = "python3 - <<'" + marker + "'\n"
    if beginning not in script:
        raise AssertionError("expected inline Python helper")
    return script.split(beginning, 1)[1].split("\n" + marker, 1)[0] + "\n"


def run_record(identifier=100, number=9, conclusion="failure"):
    return {"id": identifier, "run_number": number, "run_attempt": 2,
            "event": "pull_request", "status": "completed", "head_sha": "a" * 40,
            "repository": {"full_name": "example/library"}, "conclusion": conclusion,
            "pull_requests": [{"number": 17, "head": {"sha": "a" * 40}, "base": {"ref": "main"}}]}


def artifact(identifier=200, name="contracts-g++-native", *, expired=False, run=100, head=None):
    return {"id": identifier, "name": name, "expired": expired,
            "workflow_run": {"id": run, "head_sha": head or "a" * 40},
            "digest": "sha256:" + "c" * 64}


@unittest.skipUnless(shutil.which("bash") and shutil.which("jq"), "bash and jq are required")
class PublicationScriptTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.head, self.commit = "a" * 40, "b" * 40
        self.repository = "example/library"
        self.evidence = {"repository": self.repository, "pull_request": 17,
                         "requested_head_sha": self.head, "merged_commit_sha": self.commit}
        self.pull = {"merged": True, "base": {"ref": "main", "repo": {"full_name": self.repository}},
                     "head": {"sha": self.head}, "merge_commit_sha": self.commit}
        (self.root / "pages-evidence").mkdir()
        mock_gh = self.root / "gh"
        mock_gh.write_text(f"#!{sys.executable}\n" + '''import json, os, sys
endpoint = next(arg for arg in sys.argv[1:] if arg.startswith("repos/"))
if endpoint == "repos/example/library/git/ref/heads/main":
    print(os.environ["TEST_MAIN"])
elif endpoint == "repos/example/library/pulls/17":
    print(os.environ["TEST_PULL"])
elif endpoint == "repos/example/library/actions/runs/100/attempts/2/jobs":
    print(os.environ["TEST_BUILD"])
else:
    sys.exit("unexpected GitHub API endpoint")
''')
        mock_gh.chmod(0o755)
        self.output = self.root / "github-output"
        jobs = workflow("library-pages-deploy.yml")["jobs"]
        self.build = next(step["run"] for step in jobs["prepare"]["steps"] if step.get("id") == "build")
        self.prepare = next(step["run"] for step in jobs["prepare"]["steps"] if step.get("id") == "publication")
        self.deploy = next(step["run"] for step in jobs["deploy"]["steps"] if step.get("id") == "current")

    def run_script(self, script, *, main=None, build="success"):
        (self.root / "pages-evidence/pages-download-provenance.json").write_text(json.dumps(self.evidence))
        self.output.write_text("")
        env = dict(os.environ, PATH=str(self.root) + os.pathsep + os.environ["PATH"],
                   RUNNER_TEMP=str(self.root), GITHUB_OUTPUT=str(self.output), GITHUB_SHA=self.commit,
                   GITHUB_REPOSITORY=self.repository, PAGES_BUILD_HEAD=self.head,
                   PAGES_PREPARED_COMMIT=self.commit, TEST_MAIN=main or self.commit,
                   TEST_PULL=json.dumps(self.pull), TEST_BUILD=build, PAGES_BUILD_RUN="100", PAGES_BUILD_ATTEMPT="2")
        result = subprocess.run(["bash", "--noprofile", "--norc", "-c", script], env=env,
                                capture_output=True, text=True, timeout=10)
        return result, self.output.read_text()

    def test_prepare_and_deploy_accept_the_current_merged_head(self):
        result, outputs = self.run_script(self.build)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(outputs, "built=true\n")
        result, outputs = self.run_script(self.prepare)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(outputs, f"publish=true\ncommit={self.commit}\n")
        result, outputs = self.run_script(self.deploy)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(outputs, "publish=true\n")

    def test_skipped_build_does_not_require_an_archive(self):
        result, outputs = self.run_script(self.build, build="skipped")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(outputs, "")
        result, outputs = self.run_script(self.build, build="")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(outputs, "")

    def test_newer_main_skips_preparation_and_a_deploy_only_retry(self):
        for script in (self.prepare, self.deploy):
            result, outputs = self.run_script(script, main="c" * 40)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(outputs, "")

    def test_mismatched_evidence_or_pull_request_cannot_publish(self):
        self.evidence["requested_head_sha"] = "c" * 40
        result, outputs = self.run_script(self.prepare)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(outputs, "")
        self.evidence["requested_head_sha"] = self.head
        self.pull["head"]["sha"] = "c" * 40
        result, outputs = self.run_script(self.prepare)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(outputs, "")


class StructureTests(unittest.TestCase):
    def test_workflows_only_run_for_main_pull_requests(self):
        verify_workflow = workflow("verify.yml")
        verify = events(verify_workflow)
        pages = events(workflow("library-pages.yml"))
        self.assertEqual(set(verify), {"pull_request"})
        self.assertEqual(set(pages), {"pull_request"})
        self.assertEqual(verify["pull_request"]["branches"], ["main"])
        self.assertEqual(pages["pull_request"], {"branches": ["main"], "types": ["closed"]})
        self.assertNotIn("closed", verify["pull_request"].get("types", []))
        self.assertEqual(verify_workflow["run-name"], "Verify PR #${{ github.event.pull_request.number }}")
        self.assertEqual(events(workflow("library-pages-deploy.yml")), {
            "workflow_run": {"workflows": ["Library pages"], "types": ["completed"]}})

    def test_unmerged_preview_has_no_pages_write_or_deploy_action(self):
        value = workflow("verify.yml")
        self.assertEqual(value["permissions"], {"contents": "read"})
        for job in value["jobs"].values():
            self.assertNotIn("write", job.get("permissions", {}).values())
            for step in job.get("steps", []):
                self.assertNotIn(step.get("uses", "").split("@")[0], {
                    "actions/deploy-pages", "actions/upload-pages-artifact", "actions/configure-pages"})

    def test_publication_checks_merged_main_and_uses_reviewed_merge_commit(self):
        value = workflow("library-pages.yml")
        build = value["jobs"]["build"]
        self.assertEqual(set(value["jobs"]), {"build"})
        guard = build["if"]
        self.assertIn("pull_request.merged == true", guard)
        self.assertIn("pull_request.base.ref == 'main'", guard)
        self.assertIn("pull_request.base.repo.full_name == github.repository", guard)
        checkout = next(step for step in build["steps"] if step.get("uses", "").startswith("actions/checkout@"))
        self.assertEqual(checkout["with"]["ref"], "${{ github.event.pull_request.merge_commit_sha }}")
        self.assertFalse(checkout["with"]["persist-credentials"])
        self.assertEqual(build["permissions"], {"contents": "read", "actions": "read", "pages": "read"})
        deployment = workflow("library-pages-deploy.yml")
        self.assertEqual(deployment["permissions"], {})
        self.assertEqual(set(deployment["jobs"]), {"prepare", "deploy"})
        prepare = deployment["jobs"]["prepare"]
        deploy = deployment["jobs"]["deploy"]
        self.assertIn("github.ref == 'refs/heads/main'", prepare["if"])
        self.assertIn("workflow_run.conclusion == 'success'", prepare["if"])
        self.assertIn("workflow_run.event == 'pull_request'", prepare["if"])
        self.assertIn("workflow_run.path == '.github/workflows/library-pages.yml'", prepare["if"])
        self.assertIn("workflow_run.repository.full_name == github.repository", prepare["if"])
        self.assertTrue(all(permission == "read" for permission in prepare["permissions"].values()))
        self.assertNotIn("environment", prepare)
        self.assertEqual(deploy["needs"], "prepare")
        self.assertEqual(deploy["if"], "needs.prepare.outputs.publish == 'true'")
        self.assertEqual(deploy["environment"]["name"], "github-pages")
        self.assertEqual(deploy["permissions"]["pages"], "write")
        self.assertEqual(deploy["permissions"]["id-token"], "write")
        self.assertFalse(any(step.get("uses", "").startswith("actions/checkout@") for step in deploy["steps"]))
        downloads = [step["with"] for step in prepare["steps"] if step.get("uses", "").startswith("actions/download-artifact@")]
        self.assertEqual([step["name"] for step in downloads], [
            "library-pages-publication-report-${{ github.event.workflow_run.run_attempt }}",
            "github-pages-${{ github.event.workflow_run.run_attempt }}",
        ])
        upstream = [step["with"] for step in build["steps"] if step.get("uses", "").startswith(
            ("actions/upload-artifact@", "actions/upload-pages-artifact@"))]
        self.assertEqual([step["name"] for step in upstream], [
            "library-pages-publication-report-${{ github.run_attempt }}",
            "github-pages-${{ github.run_attempt }}",
        ])
        self.assertTrue(all(step["retention-days"] == 14 for step in upstream))
        for step in downloads:
            self.assertEqual(step["run-id"], "${{ github.event.workflow_run.id }}")
            self.assertEqual(step["digest-mismatch"], "error")
        self.assertTrue(all(step.get("if") == "steps.build.outputs.built == 'true'" for step in prepare["steps"][1:3]))
        self.assertTrue(all(step.get("if") == "steps.publication.outputs.publish == 'true'" for step in prepare["steps"][3:]))
        archive = prepare["steps"][-1]["with"]
        self.assertEqual(archive["name"], "github-pages")
        self.assertEqual(archive["retention-days"], 14)
        self.assertTrue(archive["overwrite"])
        self.assertFalse(any("artifact" in step.get("uses", "") for step in deploy["steps"]))
        self.assertEqual(deploy["steps"][0]["env"]["PAGES_PREPARED_COMMIT"], "${{ needs.prepare.outputs.commit }}")
        self.assertEqual(deploy["steps"][-1]["if"], "steps.current.outputs.publish == 'true'")
        self.assertTrue(deploy["steps"][-1]["uses"].startswith("actions/deploy-pages@"))
        configure = next(step for step in build["steps"] if step.get("uses", "").startswith("actions/configure-pages@"))
        self.assertIs(configure["with"]["enablement"], False)
        self.assertNotIn("concurrency", value)
        self.assertNotIn("concurrency", deployment)
        self.assertNotIn("concurrency", prepare)
        self.assertEqual(deploy["concurrency"], {"group": "library-pages-deploy-main", "queue": "max"})
        self.assertNotEqual(deploy["concurrency"]["group"], workflow("verify.yml")["concurrency"]["group"])

    def test_preview_waits_for_evidence_even_when_individual_checks_fail(self):
        value = workflow("verify.yml")
        docs = value["jobs"]["documentation"]
        self.assertEqual(set(docs["needs"]), {"generated", "examples", "instrumented", "coverage", "contracts", "library_checker"})
        self.assertIn("!cancelled()", docs["if"])
        self.assertIn("needs.generated.result == 'success'", docs["if"])
        self.assertNotIn("needs.examples.result == 'success'", docs["if"])
        downloads = [step for step in docs["steps"] if step.get("uses", "").startswith("actions/download-artifact@")]
        self.assertEqual({step["with"]["pattern"] for step in downloads}, {
            "local-verify-*", "instrumented-*", "contracts-*", "library-checker-*"})
        for step in downloads:
            self.assertNotIn("run-id", step["with"])
            self.assertFalse(step["with"]["merge-multiple"])
            self.assertEqual(step["with"]["path"], "${{ runner.temp }}/pages-input")
        command = next(step["run"] for step in docs["steps"] if step.get("name") == "Build preview with source-bound reports")
        self.assertIn("Scripts/build_library_pages.py", command)
        self.assertIn('--report "$RUNNER_TEMP/pages-input"', command)
        self.assertIn("--render", command)
        self.assertNotIn("--production", command)

    def test_contract_matrix_and_official_checker_shards_are_explicit(self):
        jobs = workflow("verify.yml")["jobs"]
        self.assertEqual(jobs["contracts"]["strategy"]["matrix"], {"compiler": ["g++", "clang++"], "arithmetic": ["native", "portable"]})
        self.assertEqual(jobs["library_checker"]["strategy"]["matrix"]["shard"], list(range(8)))
        command = next(step["run"] for step in jobs["library_checker"]["steps"] if "Scripts/ci_library_checker.py" in step.get("run", ""))
        self.assertIn('--base "$SIRKIT_PR_BASE_SHA"', command)
        self.assertIn("--shard-count 8", command)
        self.assertNotIn("--all", command)
        self.assertIn("--discard-test-data", command)
        self.assertIn("--case-timeout 30", command)
        self.assertIn("--compiler g++-15", command)
        self.assertIn('--cache "$RUNNER_TEMP/library-checker-cache"', command)
        upload = next(step for step in jobs["library_checker"]["steps"] if step.get("name") == "Upload metadata only")
        self.assertEqual(upload["with"]["path"], "${{ runner.temp }}/library-checker-report/result.json")
        self.assertNotIn("cache", upload["with"]["path"])

    def test_verify_job_environment_does_not_reference_runner_context(self):
        for job_id, job in workflow("verify.yml")["jobs"].items():
            for variable, value in job.get("env", {}).items():
                with self.subTest(job=job_id, variable=variable):
                    self.assertNotRegex(str(value), r"\$\{\{[^}]*\brunner\b")

    def test_auto_runs_ctest_and_checks_emitted_headers(self):
        auto = workflow("verify.yml")["jobs"]["auto_tests"]
        self.assertEqual(set(auto["strategy"]["matrix"]["compiler"]), {"g++-15", "clang++-18"})
        commands = [step.get("run", "") for step in auto["steps"]]
        self.assertTrue(any("ctest --test-dir" in command and "--no-tests=error" in command
                            for command in commands))
        self.assertTrue(any(all(part in command for part in ("--emit-weighted", "--emit-monoid",
                                                              "-std=c++20", "./generated_headers"))
                            for command in commands))

    def test_final_gate_includes_contracts_official_cases_and_documentation(self):
        gate = workflow("verify.yml")["jobs"]["result"]
        self.assertEqual(set(gate["needs"]), {"generated", "python_tests", "auto_tests", "examples", "variant_builds",
                                             "cross_architecture", "instrumented", "coverage",
                                             "guidelines", "contracts", "library_checker", "stress", "yomiyasu",
                                             "documentation"})
        command = gate["steps"][0]["run"]
        for variable in ("GENERATED_RESULT", "PYTHON_TESTS_RESULT", "AUTO_TESTS_RESULT", "CONTRACT_RESULT", "LIBRARY_CHECKER_RESULT",
                         "STRESS_RESULT", "DOCUMENTATION_RESULT", "VARIANT_BUILDS_RESULT", "CROSS_ARCH_RESULT",
                         "YOMIYASU_RESULT", "COVERAGE_RESULT"):
            self.assertIn('"$' + variable + '" == success', command)
        self.assertEqual(gate["steps"][0]["env"]["YOMIYASU_RESULT"], "${{ needs.yomiyasu.result }}")
        self.assertEqual(gate["steps"][0]["env"]["CROSS_ARCH_RESULT"], "${{ needs.cross_architecture.result }}")
        self.assertEqual(gate["steps"][0]["env"]["AUTO_TESTS_RESULT"], "${{ needs.auto_tests.result }}")

    def test_workflow_suites_share_the_pull_request_base_and_keep_final_gate(self):
        value = workflow("verify.yml")
        self.assertEqual(value["env"]["SIRKIT_PR_BASE_SHA"], "${{ github.event.pull_request.base.sha }}")
        for name in ("examples", "cross_architecture", "variant_builds", "instrumented",
                     "coverage", "library_checker", "guidelines", "stress"):
            with self.subTest(name=name):
                steps = value["jobs"][name]["steps"]
                checkout = next(step for step in steps if step.get("uses", "").startswith("actions/checkout@"))
                self.assertEqual(checkout["with"]["fetch-depth"], 0)
                self.assertTrue(any("--base" in step.get("run", "") and "SIRKIT_PR_BASE_SHA" in step["run"]
                                    for step in steps))
        self.assertEqual(value["jobs"]["result"]["if"], "always()")

    def test_yomiyasu_uses_latest_public_release_and_checks_pr_changes(self):
        steps = workflow("verify.yml")["jobs"]["yomiyasu"]["steps"]
        self.assertEqual(steps[0]["with"]["fetch-depth"], 0)
        release = next(step for step in steps if step.get("id") == "yomiyasu-release")
        self.assertIn("https://api.github.com/repos/nanaism/yomiyasu/releases/latest", release["run"])
        self.assertEqual(release["env"], {"GH_TOKEN": "${{ github.token }}"})
        self.assertIn('Authorization: Bearer $GH_TOKEN', release["run"])
        fetch = next(step["with"] for step in steps if step.get("with", {}).get("repository") == "nanaism/yomiyasu")
        self.assertEqual(fetch["ref"], "refs/tags/${{ steps.yomiyasu-release.outputs.tag }}")
        self.assertFalse(fetch["persist-credentials"])
        lint = next(step for step in steps if step.get("name") == "Lint changed documentation")
        self.assertEqual(lint["env"]["VERIFY_PR_BASE"], "${{ github.event.pull_request.base.sha }}")
        self.assertEqual(lint["env"]["YOMIYASU_TAG"], "${{ steps.yomiyasu-release.outputs.tag }}")
        self.assertIn('"$VERIFY_PR_BASE" HEAD', lint["run"])
        self.assertIn('"$linter" --fail-on error', lint["run"])

    def test_independent_checks_can_start_together(self):
        jobs = workflow("verify.yml")["jobs"]
        self.assertEqual({name for name, job in jobs.items() if job.get("needs")}, {"coverage", "documentation", "result"})
        self.assertEqual(jobs["python_tests"]["strategy"]["matrix"]["shard"], [0, 1])
        self.assertNotIn("apt-get", "\n".join(step.get("run", "") for step in jobs["generated"]["steps"]))
        for name, step_name in (("examples", "Select and run local Verify"),
                                ("variant_builds", "Verify common and compiler-specific variants on Linux"),
                                ("guidelines", "Check normal library sources")):
            with self.subTest(job=name):
                step = next(step for step in jobs[name]["steps"] if step.get("name") == step_name)
                self.assertIn("--jobs 4", step["run"])

    def test_verify_matrix_covers_amd64_arm64_and_atcoder(self):
        job = workflow("verify.yml")["jobs"]["examples"]
        self.assertEqual(job["strategy"]["matrix"], {
            "compiler": ["g++", "clang++"], "arithmetic": ["native", "portable"],
            "compile_profile": ["standard"],
            "architecture": ["amd64", "arm64"],
            "include": [{"compiler": "g++", "arithmetic": "native", "compile_profile": "atcoder", "architecture": "amd64"},
                        {"compiler": "clang++", "arithmetic": "native", "compile_profile": "atcoder-clang", "architecture": "amd64"}],
        })
        self.assertEqual(job["runs-on"], "${{ matrix.architecture == 'arm64' && 'ubuntu-26.04-arm' || 'ubuntu-26.04' }}")
        install = next(step for step in job["steps"] if step.get("name") == "Install Clang for the AtCoder profile")
        self.assertEqual(install["if"], "matrix.compile_profile == 'atcoder-clang'")
        self.assertIn("clang-21 lld-21 libc++-21-dev", install["run"])
        run = next(step for step in job["steps"] if step.get("name") == "Select and run local Verify")
        self.assertEqual(run["env"]["VERIFY_COMPILE_PROFILE"], "${{ matrix.compile_profile }}")
        self.assertIn("matrix.compile_profile == 'atcoder-clang' && 'clang++-21'", run["env"]["VERIFY_COMPILER"])
        self.assertIn('--compile-profile "$VERIFY_COMPILE_PROFILE"', run["run"])
        self.assertIn('args=(--base "$SIRKIT_PR_BASE_SHA"', run["run"])
        upload = next(step for step in job["steps"] if step.get("name") == "Upload local Verify report")
        self.assertIn("'atcoder-local-verify' || 'local-verify'", upload["with"]["name"])
        self.assertIn("matrix.architecture == 'arm64' && '-arm64' || ''", upload["with"]["name"])

    def test_instrumentation_runs_four_tests_at_a_time_and_uses_generic_qemu_toolchain(self):
        job = workflow("verify.yml")["jobs"]["instrumented"]
        step = next(step for step in job["steps"] if step.get("name") == "Run checked library tests")
        self.assertEqual(step["env"]["VERIFY_MODE"], "${{ matrix.mode }}")
        self.assertIn('options=(--jobs 4)', step["run"])
        self.assertIn('--timeout 240 --x86-baseline-sysroot "$RUNNER_TEMP/qemu-amd64"', step["run"])
        self.assertIn('"${options[@]}"', step["run"])
        runtime = next(item for item in job["steps"] if item.get("name") == "Prepare generic AMD64 build environment for QEMU")
        self.assertEqual(runtime["if"], "matrix.mode == 'coverage'")
        self.assertLess(job["steps"].index(runtime), job["steps"].index(step))
        command = runtime["run"]
        self.assertIn("#clear APT::Architecture-Variants;", command)
        self.assertIn('Dir::State::lists "$PWD/lists";', command)
        self.assertIn('Dir::State::status "$PWD/empty-status";', command)
        self.assertIn("apt-get -c generic-apt.conf update --error-on=any", command)
        self.assertIn('apt-get -c generic-apt.conf download "${packages[@]}"', command)
        self.assertIn("libc6-dev:amd64", command)
        self.assertIn("libclang-rt-18-dev:amd64", command)
        self.assertIn('ln -s usr/lib64 "$RUNNER_TEMP/qemu-amd64/lib64"', command)

    def test_coverage_matrix_merges_all_parts_before_publishing_the_report(self):
        value = workflow("verify.yml")
        jobs = value["jobs"]
        shards = jobs["instrumented"]["strategy"]["matrix"]["include"]
        count = int(value["env"]["SIRKIT_COVERAGE_SHARDS"])
        self.assertEqual([part["shard"] for part in shards if part["mode"] == "coverage"], list(range(count)))
        self.assertEqual([part["artifact"] for part in shards if part["mode"] == "coverage"],
                         [f"coverage-part-{index}" for index in range(count)])
        self.assertEqual(jobs["coverage"]["needs"], "instrumented")
        self.assertEqual(jobs["coverage"]["steps"][1]["with"]["pattern"], "coverage-part-*")
        self.assertIn("Scripts/merge_ci_coverage.py", jobs["coverage"]["steps"][2]["run"])
        self.assertEqual(jobs["coverage"]["steps"][-1]["with"]["name"], "instrumented-coverage")

    def test_variant_build_matrix_covers_each_native_os_and_architecture(self):
        job = workflow("verify.yml")["jobs"]["variant_builds"]
        self.assertEqual(job["timeout-minutes"], 30)
        targets = [
            ("ubuntu-26.04", "GCC", "x64", 1),
            ("ubuntu-26.04", "Clang", "x64", 1),
            ("ubuntu-26.04-arm", "GCC", "arm64", 1),
            ("ubuntu-26.04-arm", "Clang", "arm64", 1),
            ("windows-2025", "MSVC", "x64", 4),
            ("windows-11-vs2026-arm", "MSVC", "arm64", 4),
            ("windows-2025", "Clang", "x64", 4),
            ("windows-11-vs2026-arm", "Clang", "arm64", 4),
            ("macos-26", "Clang", "arm64", 4),
            ("macos-26-intel", "Clang", "x64", 8),
        ]
        self.assertEqual(job["strategy"]["matrix"]["include"], [
            {"os": operating_system, "compiler": compiler, "arch": arch, "shard": index, "shards": count}
            for operating_system, compiler, arch, count in targets for index in range(count)
        ])
        developer = next(step for step in job["steps"] if step.get("name") == "Find Visual Studio developer command")
        self.assertIn("Microsoft.VisualStudio.Component.VC.Tools.ARM64", developer["run"])
        self.assertIn("vcvarsall.bat", developer["run"])
        windows = next(step for step in job["steps"] if "MSVC-specific variants on Windows" in step.get("name", ""))
        self.assertEqual(windows["shell"], "cmd")
        self.assertEqual(windows["env"]["SIRKIT_MSVC_ARCH"], "${{ matrix.arch }}")
        self.assertIn('call "%SIRKIT_VCVARS%" %SIRKIT_MSVC_ARCH%', windows["run"])
        self.assertIn("python -X utf8 Scripts/verify_variants.py", windows["run"])
        self.assertIn("--compiler MSVC --syntax-only --run-tests", windows["run"])
        linux = next(step for step in job["steps"] if "on Linux" in step.get("name", ""))
        self.assertIn("--gcc g++-15 --clang clang++-18", linux["run"])
        self.assertIn("--run-tests", linux["run"])
        self.assertIn("--summary", linux["run"])
        self.assertIn("--summary", windows["run"])
        clang_windows = next(step for step in job["steps"] if "Clang-specific variants on Windows" in step.get("name", ""))
        self.assertIn("aarch64-pc-windows-msvc", clang_windows["env"]["SIRKIT_CLANG_TARGET"])
        self.assertIn("x86_64-pc-windows-msvc", clang_windows["env"]["SIRKIT_CLANG_TARGET"])
        self.assertIn('--clang "%SIRKIT_WINDOWS_CLANG%"', clang_windows["run"])
        self.assertIn('--clang-target "%SIRKIT_CLANG_TARGET%" --syntax-only --run-tests', clang_windows["run"])
        shard_options = "--shard-index ${{ matrix.shard }} --shard-count ${{ matrix.shards }}"
        self.assertIn(shard_options, windows["run"])
        self.assertIn(shard_options, clang_windows["run"])
        self.assertNotIn("--shard-index", linux["run"])
        macos = next(step for step in job["steps"] if "Clang-specific variants on macOS" in step.get("name", ""))
        self.assertEqual(macos["if"], "runner.os == 'macOS'")
        self.assertIn("matrix.arch == 'arm64' && 'arm64' || 'x86_64'", macos["env"]["SIRKIT_MACOS_ARCH"])
        self.assertIn('test "$(uname -m)" = "$SIRKIT_MACOS_ARCH"', macos["run"])
        self.assertIn("xcrun --sdk macosx --find clang++", macos["run"])
        self.assertIn("!defined(__apple_build_version__) || !defined(_LIBCPP_VERSION)", macos["run"])
        self.assertIn('--clang "$clang" --clang-target "$target"', macos["run"])
        self.assertIn("--syntax-only --run-tests", macos["run"])
        self.assertIn(shard_options, macos["run"])
        artifacts = next(step for step in job["steps"] if step.get("uses", "").startswith("actions/upload-artifact@"))
        self.assertIn("matrix.arch == 'arm64' && '-ARM64'", artifacts["with"]["name"])
        self.assertIn("runner.os == 'Windows' && matrix.compiler == 'Clang' && '-Windows'", artifacts["with"]["name"])
        self.assertIn("runner.os == 'macOS' && '-macOS'", artifacts["with"]["name"])
        self.assertIn("matrix.shards > 1 && format('-shard-{0}', matrix.shard)", artifacts["with"]["name"])

    def test_windows_amd64_uses_verified_clang_before_compiling_against_msvc_stl(self):
        steps = workflow("verify.yml")["jobs"]["variant_builds"]["steps"]
        install = next(step for step in steps if step.get("name") == "Install pinned Clang on Windows AMD64")
        check = next(step for step in steps if "Clang-specific variants on Windows" in step.get("name", ""))
        self.assertLess(steps.index(install), steps.index(check))
        self.assertEqual(install["if"], "runner.os == 'Windows' && matrix.compiler == 'Clang' && matrix.arch == 'x64'")
        self.assertGreaterEqual(int(install["env"]["SIRKIT_LLVM_VERSION"].split(".")[0]), 22)
        self.assertRegex(install["env"]["SIRKIT_LLVM_SHA256"], r"^[0-9a-f]{64}$")
        self.assertIn("github.com/llvm/llvm-project/releases/download/", install["run"])
        self.assertLess(install["run"].index("Get-FileHash"), install["run"].index("Start-Process"))
        self.assertIn('"SIRKIT_WINDOWS_CLANG=$clang" >> $env:GITHUB_ENV', install["run"])
        self.assertLess(check["run"].index("-fsyntax-only"), check["run"].index("Scripts/verify_variants.py"))

    def test_cross_architecture_matrix_executes_checked_and_unchecked_binaries(self):
        job = workflow("verify.yml")["jobs"]["cross_architecture"]
        self.assertEqual(job["strategy"]["matrix"]["compiler"], ["GCC", "Clang"])
        self.assertEqual(job["strategy"]["matrix"]["target"], ["loongarch64", "riscv64", "ppc64le", "s390x"])
        self.assertEqual(job["strategy"]["matrix"]["include"], [
            {"target": "loongarch64", "toolchain": "loongarch64-linux-gnu"},
            {"target": "riscv64", "toolchain": "riscv64-linux-gnu"},
            {"target": "ppc64le", "toolchain": "powerpc64le-linux-gnu"},
            {"target": "s390x", "toolchain": "s390x-linux-gnu"},
        ])
        full = next(step for step in job["steps"] if step.get("name") == "Run affected local Verify in QEMU")
        self.assertIn('Scripts/ci_verify.py --base "$SIRKIT_PR_BASE_SHA"', full["run"])
        self.assertIn('--qemu "qemu-$SIRKIT_CROSS_TARGET" --fallback', full["run"])
        self.assertIn("compiler=clang++-18", full["run"])
        self.assertIn("--target=$SIRKIT_CROSS_TOOLCHAIN", full["run"])
        self.assertIn("--compiler-arg=$arg", full["run"])
        artifact = next(step for step in job["steps"] if step.get("uses", "").startswith("actions/upload-artifact@"))
        self.assertEqual(artifact["with"]["name"], "qemu-verify-${{ matrix.compiler }}-${{ matrix.target }}")
        self.assertIn("for mode in checked skip", full["run"])
        self.assertIn("-DSKIP_RUNTIME_CHECKS", full["run"])
        self.assertIn('timeout 120 "qemu-$SIRKIT_CROSS_TARGET" "$binary"', full["run"])
        riscv = next(step for step in job["steps"] if "Run standard C++ library downloads on RISC-V" == step.get("name"))
        self.assertEqual(riscv["if"], "matrix.target == 'riscv64'")
        self.assertIn("Scripts/verify_simd_distributions.py --architecture other --qemu qemu-riscv64", riscv["run"])
        self.assertIn("--compiler-arg=-march=rv64gc --compiler-arg=-mabi=lp64d", riscv["run"])

    def test_native_verify_compiles_architecture_downloads(self):
        job = workflow("verify.yml")["jobs"]["examples"]
        step = next(step for step in job["steps"] if step.get("name") == "Run CPU-specific library downloads")
        self.assertEqual(step["if"], "matrix.compile_profile == 'standard' && matrix.arithmetic == 'native'")
        self.assertIn("matrix.architecture == 'arm64' && 'arm64' || 'x86-64'", step["env"]["SIRKIT_DOWNLOAD_ARCH"])
        self.assertIn('--architecture "$SIRKIT_DOWNLOAD_ARCH"', step["run"])
        self.assertIn("--architecture other", step["run"])

    def test_performance_comparisons_are_not_scheduled_in_ci(self):
        jobs = workflow("verify.yml")["jobs"]
        self.assertNotIn("performance", jobs)
        self.assertNotIn("all_performance", jobs)
        for path in (ROOT / ".github/workflows").glob("*.yml"):
            commands = path.read_text()
            for script in ("ci_performance_all.py", "ci_benchmark.py", "create_performance_reference.py"):
                self.assertNotIn(script, commands)

    def test_max_cases_run_once_outside_matrices_and_quick_is_not_used_in_ci(self):
        jobs = workflow("verify.yml")["jobs"]
        stress = jobs["stress"]
        self.assertNotIn("strategy", stress)
        command = next(step["run"] for step in stress["steps"] if step.get("name") == "Run deterministic full-size cases")
        self.assertIn("Scripts/ci_stress.py", command)
        self.assertNotIn("--quick", command)
        self.assertNotIn("--case ", command)
        self.assertIn("--case-timeout 60", command)
        upload = next(step for step in stress["steps"] if step.get("uses", "").startswith("actions/upload-artifact@"))
        self.assertNotIn(".in", upload["with"]["path"])
        self.assertNotIn(".out", upload["with"]["path"])

    def test_documentation_tools_are_pinned_and_reports_are_outside_checkout(self):
        self.assertEqual((ROOT / ".competitive-verifier/requirements.txt").read_text().strip(), "competitive-verifier==4.2.2")
        for steps in [workflow("verify.yml")["jobs"]["documentation"]["steps"], workflow("library-pages.yml")["jobs"]["build"]["steps"]]:
            python = next(step for step in steps if step.get("uses", "").startswith("actions/setup-python@"))
            ruby = next(step for step in steps if step.get("uses", "").startswith("ruby/setup-ruby@"))
            self.assertEqual(python["with"]["python-version"], "3.12")
            self.assertEqual(ruby["with"], {"ruby-version": "3.3", "bundler": "2.6.9"})
            self.assertTrue(any("pip install -r .competitive-verifier/requirements.txt" in step.get("run", "") for step in steps))
        production = next(step["run"] for step in workflow("library-pages.yml")["jobs"]["build"]["steps"] if step.get("name") == "Build the merged main site")
        self.assertIn("--production", production)
        self.assertIn('--output "$RUNNER_TEMP/library-pages"', production)


@unittest.skipUnless(shutil.which("jq"), "jq is required to exercise the publication check")
class PublicationCommitTests(unittest.TestCase):
    def execute(self, *, main=None, merged=True, prepared=None):
        commit, head = "b" * 40, "a" * 40
        job, identifier = ("prepare", "publication") if prepared is None else ("deploy", "current")
        command = next(step["run"] for step in workflow("library-pages-deploy.yml")["jobs"][job]["steps"]
                       if step.get("id") == identifier)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            evidence = root / "pages-evidence"
            evidence.mkdir()
            (evidence / "pages-download-provenance.json").write_text(json.dumps({
                "repository": "example/library", "pull_request": 17,
                "requested_head_sha": head, "merged_commit_sha": commit,
            }))
            gh = root / "gh"
            gh.write_text("#!/usr/bin/env python3\nimport os, sys\n"
                          "if 'repos/example/library/git/ref/heads/main' in sys.argv:\n"
                          "    print(os.environ['TEST_MAIN_SHA'])\n"
                          "elif 'repos/example/library/pulls/17' in sys.argv:\n"
                          "    print(os.environ['TEST_PR_JSON'])\n"
                          "else:\n    sys.exit(1)\n")
            gh.chmod(0o700)
            output = root / "output"
            environment = dict(os.environ, PATH=str(root) + os.pathsep + os.environ["PATH"], RUNNER_TEMP=str(root),
                               GITHUB_OUTPUT=str(output), GITHUB_REPOSITORY="example/library", GITHUB_SHA=commit,
                               PAGES_BUILD_HEAD=head, PAGES_PREPARED_COMMIT=prepared or "", TEST_MAIN_SHA=main or commit,
                               TEST_PR_JSON=json.dumps({"merged": merged, "merge_commit_sha": commit,
                                                        "head": {"sha": head}, "base": {"ref": "main", "repo": {
                                                            "full_name": "example/library"}}}))
            process = subprocess.run(["bash", "-c", command], env=environment, capture_output=True, text=True)
            return process, output.read_text() if output.exists() else ""

    def test_only_current_merged_main_can_publish(self):
        process, output = self.execute()
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(output, f"publish=true\ncommit={'b' * 40}\n")
        process, output = self.execute(main="c" * 40)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(output, "")
        process, output = self.execute(merged=False)
        self.assertNotEqual(process.returncode, 0)
        self.assertEqual(output, "")

    def test_deploy_retry_rechecks_current_main_and_requires_the_prepared_commit(self):
        process, output = self.execute(prepared="b" * 40)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(output, "publish=true\n")
        process, output = self.execute(prepared="b" * 40, main="c" * 40)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(output, "")
        process, output = self.execute(prepared="c" * 40)
        self.assertNotEqual(process.returncode, 0)
        self.assertEqual(output, "")


class ProvenanceTests(unittest.TestCase):
    def helper(self):
        step = next(step for step in workflow("verify.yml")["jobs"]["examples"]["steps"] if step.get("name") == "Attach report provenance")
        return python_block(step["run"], "PYPROVENANCE")

    def test_append_execution_origin_preserves_source_sha_results_and_status(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "result.json"
            original = {"status": "FAIL", "checked": True, "source_hashes": {"Graph/Low_Link.cpp": "a" * 64}, "results": [], "provenance": {"existing": "retained"}}
            path.write_text(json.dumps(original))
            environment = dict(os.environ, REPORT_FILE=str(path), GITHUB_SHA="b" * 40,
                               GITHUB_RUN_ID="123", GITHUB_RUN_ATTEMPT="2", GITHUB_REPOSITORY="example/library",
                               GITHUB_JOB="examples", SIRKIT_PR_HEAD_SHA="c" * 40, RUNNER_ARCH="ARM64")
            subprocess.run([sys.executable, "-c", self.helper()], env=environment, check=True)
            actual = json.loads(path.read_text())
            self.assertEqual({key: value for key, value in actual.items() if key != "provenance"}, {key: value for key, value in original.items() if key != "provenance"})
            self.assertEqual(actual["provenance"]["existing"], "retained")
            self.assertEqual(actual["provenance"]["github_run_id"], "123")
            self.assertEqual(actual["provenance"]["pull_request_head_sha"], "c" * 40)
            self.assertEqual(actual["provenance"]["runner_arch"], "ARM64")

    def test_missing_report_is_not_fabricated(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "missing.json"
            subprocess.run([sys.executable, "-c", self.helper()], env=dict(os.environ, REPORT_FILE=str(path)), check=True)
            self.assertFalse(path.exists())


class ArtifactSelectionTests(unittest.TestCase):
    def helper(self):
        step = next(step for step in workflow("library-pages.yml")["jobs"]["build"]["steps"] if step.get("id") == "reports")
        return python_block(step["run"], "PYREPORTS")

    def execute(self, runs, artifacts, *, failure=False, overrides=None):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "bin").mkdir()
            (root / "runs.json").write_text(json.dumps([{"workflow_runs": runs}]))
            (root / "artifacts.json").write_text(json.dumps([{"artifacts": artifacts}]))
            gh = root / "bin/gh"
            gh.write_text("#!/usr/bin/env python3\nimport json,os,sys\nfrom pathlib import Path\nroot=Path(os.environ['FAKE_GH_ROOT'])\nwith(root/'calls.jsonl').open('a')as out:out.write(json.dumps(sys.argv[1:])+'\\n')\nif os.environ.get('FAKE_GH_FAILURE')=='1':sys.exit(1)\nname='runs.json'if any('verify.yml/runs'in arg for arg in sys.argv)else'artifacts.json'\nprint((root/name).read_text())\n")
            gh.chmod(0o700)
            environment = dict(os.environ, PATH=str(root / "bin") + os.pathsep + os.environ["PATH"],
                               FAKE_GH_ROOT=str(root), FAKE_GH_FAILURE="1" if failure else "0",
                               PAGES_REPOSITORY="example/library", PAGES_PR_HEAD="a" * 40,
                               PAGES_PR_HEAD_REPOSITORY="example/library", PAGES_PR_HEAD_REF="dev",
                               PAGES_PR_NUMBER="17", PAGES_MERGE_COMMIT="b" * 40,
                               RUNNER_TEMP=str(root), GITHUB_OUTPUT=str(root / "output"), GH_TOKEN="not-a-real-token")
            environment.update(overrides or {})
            process = subprocess.run([sys.executable, "-c", self.helper()], env=environment, capture_output=True, text=True)
            metadata = json.loads((root / "pages-download-provenance.json").read_text()) if (root / "pages-download-provenance.json").exists() else None
            output = (root / "output").read_text() if (root / "output").exists() else ""
            calls = [json.loads(line) for line in (root / "calls.jsonl").read_text().splitlines()] if (root / "calls.jsonl").exists() else []
            return process, metadata, output, calls

    def test_exact_head_and_pr_choose_latest_completed_run_without_assuming_pass(self):
        wrong_head = run_record(101, 100)
        wrong_head["head_sha"] = "d" * 40
        active = run_record(102, 101)
        active["status"] = "in_progress"
        other_pr = run_record(103, 102)
        other_pr["pull_requests"][0]["number"] = 18
        runs = [run_record(50, 8, "success"), run_record(), wrong_head, active, other_pr]
        artifacts = [artifact(200), artifact(201), artifact(202, expired=True),
                     artifact(203, name="library-pages-preview"), artifact(204, run=999),
                     artifact(205, name="instrumented-coverage")]
        process, metadata, output, calls = self.execute(runs, artifacts)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(metadata["selection_status"], "AVAILABLE")
        self.assertEqual(metadata["run"]["id"], 100)
        self.assertEqual(metadata["run"]["conclusion"], "failure")
        self.assertEqual(metadata["requested_head_sha"], "a" * 40)
        self.assertEqual({row["id"] for row in metadata["artifacts"]}, {201, 205})
        self.assertIn("run_id=100", output)
        self.assertIn("artifact_ids=201,205", output)
        self.assertIn("head_sha=" + "a" * 40, calls[0])
        self.assertTrue(all("--method" in call and "GET" in call for call in calls))
        self.assertTrue(all("not-a-real-token" not in arg for call in calls for arg in call))

    def test_empty_pull_requests_uses_only_the_exact_verify_run_name_and_head(self):
        matching = run_record()
        matching.update(pull_requests=[], display_title="Verify PR #17", head_branch="dev",
                        head_repository={"full_name": "example/library"})
        other_pr = run_record()["pull_requests"]
        other_pr[0]["number"] = 18
        mismatches = [dict(matching, **fields) for fields in (
            {"display_title": "Verify PR #18"},
            {"head_branch": "other"},
            {"head_repository": {"full_name": "other/library"}},
            {"head_sha": "d" * 40},
            {"pull_requests": other_pr},
        )]
        for index, row in enumerate(mismatches, start=101):
            row.update(id=index, run_number=index)
        process, metadata, output, _ = self.execute([matching, *mismatches], [artifact()])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(metadata["selection_status"], "AVAILABLE")
        self.assertEqual(metadata["run"]["id"], 100)
        self.assertIn("artifact_ids=200\n", output)

    def test_no_matching_run_is_unavailable_with_an_empty_existing_report_directory(self):
        wrong = run_record()
        wrong["head_sha"] = "c" * 40
        process, metadata, output, calls = self.execute([wrong], [artifact()])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(metadata["selection_status"], "UNAVAILABLE")
        self.assertIsNone(metadata["run"])
        self.assertIn("artifact_ids=\n", output)
        self.assertIn("::warning::", process.stdout)
        self.assertEqual(len(calls), 1)

    def test_publish_only_downloads_correctness_and_instrumentation_reports(self):
        valid = [artifact(200), artifact(201, name="library-checker-7"),
                 artifact(202, name="local-verify-g++-native"),
                 artifact(203, name="local-verify-arm64-clang++-portable")]
        obsolete = [artifact(300 + i, name=name) for i, name in enumerate((
            "representative-performance", "all-library-performance-7",
            "atcoder-all-library-performance-7", "atcoder-representative-performance",
            "atcoder-local-verify-g++-native", "local-verify-arm64-clang++-unknown"))]
        process, metadata, output, _ = self.execute([run_record()], valid + obsolete)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual({row["id"] for row in metadata["artifacts"]}, {200, 201, 202, 203})
        self.assertIn("artifact_ids=200,201,203,202\n", output)

    def test_api_failure_is_recorded_without_inventing_results(self):
        process, metadata, output, calls = self.execute([run_record()], [artifact()], failure=True)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(metadata["selection_status"], "UNAVAILABLE")
        self.assertEqual(metadata["error_kind"], "CalledProcessError")
        self.assertEqual(metadata["artifacts"], [])
        self.assertIn("artifact_ids=\n", output)
        self.assertNotIn("not-a-real-token", json.dumps(metadata))

    def test_expired_wrong_origin_unrecognized_and_invalid_artifact_ids_are_not_downloaded(self):
        artifacts = [artifact(1, expired=True), artifact(2, head="d" * 40),
                     artifact(3, name="../../outside"), artifact(True), artifact(5, run=999)]
        process, metadata, output, calls = self.execute([run_record()], artifacts)
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(metadata["artifacts"], [])
        self.assertEqual(metadata["selection_status"], "UNAVAILABLE")
        self.assertIn("artifact_ids=\n", output)

    def test_untrusted_api_rows_or_event_fields_cannot_select_a_run(self):
        wrong = run_record()
        wrong["repository"] = {"full_name": "other/library"}
        process, metadata, output, calls = self.execute([wrong], [artifact()])
        self.assertEqual(process.returncode, 0)
        self.assertIsNone(metadata["run"])
        for overrides in ({"PAGES_REPOSITORY": "x;touch injected"}, {"PAGES_PR_HEAD": "$(touch injected)"}):
            with self.subTest(overrides=overrides):
                process, metadata, output, calls = self.execute([run_record()], [artifact()], overrides=overrides)
                self.assertNotEqual(process.returncode, 0)
                self.assertIsNone(metadata)
                self.assertEqual(calls, [])


if __name__ == "__main__":
    unittest.main()
