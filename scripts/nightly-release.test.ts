import { describe, expect, test } from "bun:test";
import { chmodSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import {
  applyManifestVersion,
  compareNightlies,
  decideNightly,
  latestNightly,
  manifestVersion,
  nextBaseVersion,
  nightlyMeta,
  nightlyVersion,
  previousTag,
} from "./nightly-release.ts";

const here = dirname(fileURLToPath(import.meta.url));
const repo = join(here, "..");
const script = join(repo, "scripts/nightly-release.ts");

function release(tagName: string, publishedAt: string, extra: Partial<{ isPrerelease: boolean; isDraft: boolean }> = {}) {
  return { tagName, publishedAt, isPrerelease: /-nightly\./.test(tagName), isDraft: false, ...extra };
}

describe("nightly version", () => {
  test("base is the patch after app/package.blood", () => {
    expect(nextBaseVersion("0.1.0")).toBe("0.1.1");
    expect(nextBaseVersion("0.1.0-nightly.20261224.1")).toBe("0.1.1");
    expect(() => nextBaseVersion("0.1")).toThrow();
  });

  test("version, tag and name carry date, run number and short sha", () => {
    const meta = nightlyMeta("0.1.1", "20261224", 42, "a1b2c3d4e5f6");
    expect(meta.version).toBe("0.1.1-nightly.20261224.42");
    expect(meta.tag).toBe("v0.1.1-nightly.20261224.42");
    expect(meta.name).toBe("TsuruPDF Blood Nightly 0.1.1-nightly.20261224.42 (a1b2c3d)");
  });

  test("apply swaps only the version line of the manifest", () => {
    const source = readFileSync(join(repo, "app/package.blood"), "utf8");
    const current = manifestVersion(source);
    expect(current).toMatch(/^\d+\.\d+\.\d+$/);
    const target = `${nextBaseVersion(current)}-nightly.20261224.42`;
    const patched = applyManifestVersion(source, target);
    expect(manifestVersion(patched)).toBe(target);
    expect(patched).toBe(source.replace(`version: "${current}"`, `version: "${target}"`));
    expect(applyManifestVersion(patched, target)).toBe(patched);
    expect(() => applyManifestVersion('Package { name: "tsuro" }', target)).toThrow();
  });

  test("nightly order uses version, ignores drafts and stable tags", () => {
    const a = nightlyVersion("v0.1.1-nightly.20261224.1")!;
    const b = nightlyVersion("v0.1.1-nightly.20261224.42")!;
    expect(compareNightlies(a, b)).toBeLessThan(0);
    expect(nightlyVersion("v0.1.1")).toBeNull();
    const releases = [
      release("v0.1.1-nightly.20261224.42", "2026-12-24T10:00:00Z"),
      release("v0.1.1-nightly.20261224.1", "2026-12-24T11:00:00Z"),
      release("v0.1.2-nightly.20261225.1", "2026-12-25T12:00:00Z", { isDraft: true }),
      release("v0.1.0", "2026-12-20T12:00:00Z"),
    ];
    expect(latestNightly(releases)?.tagName).toBe("v0.1.1-nightly.20261224.42");
    expect(previousTag(releases)).toBe("v0.1.1-nightly.20261224.42");
    expect(previousTag([releases[0]!])).toBe("v0.1.1-nightly.20261224.42");
  });
});

describe("nightly gate", () => {
  const base = { event: "schedule", dryRun: false, paused: false, hasNightly: true, inGap: false, status: "ahead" };

  test("schedule and push publish only with new commits and 6 h gap", () => {
    expect(decideNightly(base).run).toBe(true);
    expect(decideNightly({ ...base, event: "push" }).run).toBe(true);
    expect(decideNightly({ ...base, inGap: true }).run).toBe(false);
    expect(decideNightly({ ...base, status: "identical" }).run).toBe(false);
    expect(decideNightly({ ...base, paused: true }).run).toBe(false);
    expect(decideNightly({ ...base, hasNightly: false }).run).toBe(true);
  });

  test("dry run, manual dispatch and other events", () => {
    expect(decideNightly({ ...base, dryRun: true, event: "workflow_dispatch" }).run).toBe(true);
    expect(decideNightly({ ...base, event: "workflow_dispatch", inGap: true }).run).toBe(true);
    expect(decideNightly({ ...base, event: "pull_request" }).run).toBe(false);
  });

  test("plan writes version, tag and reason to GITHUB_OUTPUT", () => {
    const root = mkdtempSync(join(tmpdir(), "tsuro-nightly-"));
    try {
      const bin = join(root, "bin");
      mkdirSync(bin, { recursive: true });
      const draft = join(root, "releases.json");
      writeFileSync(
        draft,
        JSON.stringify([
          { tagName: "v0.1.1-nightly.20261223.10", isPrerelease: true, isDraft: false, publishedAt: "2026-12-23T10:00:00Z" },
          { tagName: "v0.1.0", isPrerelease: false, isDraft: false, publishedAt: "2026-12-20T10:00:00Z" },
        ]),
      );
      writeFileSync(
        join(bin, "gh"),
        `#!/bin/bash
if [ "$1" = release ]; then cat "${draft}"; exit 0; fi
if [ "$1" = api ]; then echo ahead; exit 0; fi
exit 1
`,
      );
      chmodSync(join(bin, "gh"), 0o755);
      const output = join(root, "output");
      writeFileSync(output, "");
      const result = Bun.spawnSync(["bun", script, "plan"], {
        cwd: repo,
        env: {
          PATH: `${bin}:${process.env.PATH ?? ""}`,
          GITHUB_EVENT_NAME: "schedule",
          GITHUB_REF: "refs/heads/main",
          GITHUB_SHA: "a1b2c3d4e5f6",
          GITHUB_RUN_NUMBER: "42",
          GITHUB_REPOSITORY: "claudiumio/tsurupdf-blood",
          GITHUB_OUTPUT: output,
          TSURU_NIGHTLY_DATE: "20261224",
        },
      });
      expect(result.exitCode).toBe(0);
      const values = Object.fromEntries(
        readFileSync(output, "utf8").trim().split("\n").map((line) => line.split("=")),
      );
      const base = nextBaseVersion(manifestVersion(readFileSync(join(repo, "app/package.blood"), "utf8")));
      expect(values.run).toBe("true");
      expect(values.version).toBe(`${base}-nightly.20261224.42`);
      expect(values.tag).toBe(`v${base}-nightly.20261224.42`);
      expect(values.previous_tag).toBe("v0.1.1-nightly.20261223.10");
    } finally {
      rmSync(root, { recursive: true, force: true });
    }
  });
});
