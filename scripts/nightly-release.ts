#!/usr/bin/env bun
/**
 * TsuruPDF Blood nightly: version, tag and publish gate.
 *
 * One subcommand for each workflow point:
 *   plan          decide whether the build runs and write version/tag/name to GITHUB_OUTPUT
 *   apply         write the nightly version into app/package.blood
 *   assert-order  refuse publishing a nightly older than the last published one
 *
 * The version is the patch after app/package.blood, the UTC date and the
 * run_number (`0.1.1-nightly.20261224.42`), the tag is `v<version>` per build,
 * and a build only runs after 6 h and when main is ahead of the last nightly.
 * The same gate applies to the schedule tick and to the merge on main.
 */
import { appendFileSync, readFileSync, writeFileSync } from "node:fs";

/** Same interval as the stable channel: at most ~4 builds per day. */
export const GAP_MS = 6 * 60 * 60 * 1000;

const MANIFEST = "app/package.blood";
const NIGHTLY_TAG = /^v?(\d+)\.(\d+)\.(\d+)-nightly\.(\d{8})\.(\d+)$/;

export type Release = {
  tagName: string;
  isPrerelease: boolean;
  isDraft: boolean;
  publishedAt: string;
};

export type Decision = { run: boolean; reason: string };

/** `0.1.0` -> `0.1.1`: the nightly precedes the next stable, never the current one. */
export function nextBaseVersion(version: string): string {
  const core = version
    .trim()
    .replace(/^v/i, "")
    .replace(/[-+].*$/, "");
  const match = /^(\d+)\.(\d+)\.(\d+)$/.exec(core);
  if (!match) {
    throw new Error(`invalid version in ${MANIFEST}: ${version}`);
  }
  return `${match[1]}.${match[2]}.${Number(match[3]) + 1}`;
}

/** `v0.1.1-nightly.20261224.42` -> `[0, 1, 1, 20261224, 42]`; `null` outside the format. */
export function nightlyVersion(tag: string): number[] | null {
  const match = NIGHTLY_TAG.exec(tag.trim());
  return match ? match.slice(1).map(Number) : null;
}

export function compareNightlies(left: number[], right: number[]): number {
  for (let i = 0; i < Math.max(left.length, right.length); i++) {
    const difference = (left[i] ?? 0) - (right[i] ?? 0);
    if (difference !== 0) return difference;
  }
  return 0;
}

export function nightlyMeta(base: string, date: string, runNumber: number, sha: string) {
  if (!/^\d{8}$/.test(date)) throw new Error(`nightly date outside YYYYMMDD: ${date}`);
  if (!Number.isInteger(runNumber) || runNumber < 1) {
    throw new Error(`invalid run_number: ${runNumber}`);
  }
  if (!/^[0-9a-f]{7,40}$/i.test(sha)) throw new Error(`invalid sha: ${sha}`);
  const shortSha = sha.slice(0, 7);
  const version = `${base}-nightly.${date}.${runNumber}`;
  return {
    version,
    tag: `v${version}`,
    name: `TsuruPDF Blood Nightly ${version} (${shortSha})`,
    shortSha,
  };
}

export function manifestVersion(source: string): string {
  const match = /^[ \t]*version:[ \t]*"([^"]*)"$/m.exec(source);
  if (!match) throw new Error(`${MANIFEST} has no \`version: "…"\` line`);
  return match[1]!;
}

/** Replaces only the version line; the rest of the manifest stays identical. */
export function applyManifestVersion(source: string, version: string): string {
  const pattern = /^([ \t]*version:[ \t]*)"[^"]*"$/m;
  if (!pattern.test(source)) {
    throw new Error(`${MANIFEST} has no \`version: "…"\` line`);
  }
  return source.replace(pattern, `$1"${version}"`);
}

/**
 * Decides whether this run publishes. `status` is the `compareCommits` result
 * between the last nightly and the head of main (`ahead`, `identical`, `behind`,
 * `diverged`). Schedule and push on main pass through the same gate.
 */
export function decideNightly(input: {
  event: string;
  dryRun: boolean;
  paused: boolean;
  hasNightly: boolean;
  inGap: boolean;
  status: string | null;
}): Decision {
  if (input.dryRun) {
    return { run: true, reason: "dry run: build and keep the artifact, no release" };
  }
  if (input.event === "workflow_dispatch") {
    return { run: true, reason: "manual dispatch" };
  }
  if (input.event !== "schedule" && input.event !== "push") {
    return { run: false, reason: `event ${input.event} does not publish nightly` };
  }
  if (input.paused) {
    return { run: false, reason: "PAUSE_NIGHTLY=true: nightly paused" };
  }
  if (!input.hasNightly) {
    return { run: true, reason: "no nightly published yet" };
  }
  if (input.inGap) {
    return { run: false, reason: "last nightly published less than 6 h ago" };
  }
  if (input.status !== "ahead") {
    return { run: false, reason: `main is ${input.status ?? "uncompared"} relative to the last nightly` };
  }
  return { run: true, reason: "new commits and the 6 h interval passed" };
}

/** Highest published version, not the newest by date: a rerun may publish late. */
export function latestNightly(releases: Release[]): Release | null {
  let latest: Release | null = null;
  let latestVersion: number[] | null = null;
  for (const release of releases) {
    if (release.isDraft) continue;
    const version = nightlyVersion(release.tagName);
    if (!version) continue;
    if (!latestVersion || compareNightlies(version, latestVersion) > 0) {
      latest = release;
      latestVersion = version;
    }
  }
  return latest;
}

export function latestStable(releases: Release[]): Release | null {
  return releases.find((release) => !release.isDraft && !release.isPrerelease) ?? null;
}

function stableVersion(tag: string): number[] | null {
  const match = /^v?(\d+)\.(\d+)\.(\d+)$/.exec(tag.trim());
  return match ? match.slice(1).map(Number) : null;
}

/**
 * Base for the notes: the highest published release. After a stable release,
 * the next nightly starts from it, not from the last nightly already inside it.
 */
export function previousTag(releases: Release[]): string {
  const latest = latestNightly(releases);
  const stable = latestStable(releases);
  if (!stable) return latest?.tagName ?? "";
  if (!latest) return stable.tagName;
  const stableCore = stableVersion(stable.tagName);
  const nightlyCore = nightlyVersion(latest.tagName)?.slice(0, 3) ?? null;
  if (stableCore && nightlyCore && compareNightlies(stableCore, nightlyCore) >= 0) {
    return stable.tagName;
  }
  return latest.tagName;
}

const RELEASE_FIELDS = "tagName,isPrerelease,isDraft,publishedAt";

function gh(args: string[]): string {
  const result = Bun.spawnSync(["gh", ...args], { stdout: "pipe", stderr: "pipe" });
  if (result.exitCode !== 0) {
    throw new Error(
      `gh ${args.join(" ")} exited with ${result.exitCode}: ${new TextDecoder().decode(result.stderr).trim()}`,
    );
  }
  return new TextDecoder().decode(result.stdout);
}

function listReleases(repo: string): Release[] {
  const raw = gh([
    "release",
    "list",
    "-R",
    repo,
    "--limit",
    "100",
    "--json",
    RELEASE_FIELDS,
  ]);
  return JSON.parse(raw) as Release[];
}

function compareStatus(repo: string, base: string, head: string): string {
  return gh([
    "api",
    `repos/${repo}/compare/${encodeURIComponent(base)}...${encodeURIComponent(head)}`,
    "--jq",
    ".status",
  ]).trim();
}

function utcToday(): string {
  return new Date().toISOString().slice(0, 10).replaceAll("-", "");
}

function requireEnv(name: string): string {
  const value = process.env[name];
  if (!value) throw new Error(`missing variable ${name}`);
  return value;
}

function writeOutputs(entries: [string, string][]) {
  const text = entries.map(([key, value]) => `${key}=${value}\n`).join("");
  const path = process.env.GITHUB_OUTPUT;
  if (path) appendFileSync(path, text);
  else process.stdout.write(text);
}

function plan() {
  const event = requireEnv("GITHUB_EVENT_NAME");
  const sha = requireEnv("GITHUB_SHA");
  const repo = requireEnv("GITHUB_REPOSITORY");
  const ref = process.env.GITHUB_REF ?? "";
  const runNumber = Number(requireEnv("GITHUB_RUN_NUMBER"));
  const dryRun = process.env.DRY_RUN === "true";
  const paused = process.env.PAUSE_NIGHTLY === "true";

  if (event === "workflow_dispatch" && !dryRun && ref !== "refs/heads/main") {
    throw new Error(
      `nightly publishes only from main; this dispatch came from ${ref}. Use dry_run=true for a branch build.`,
    );
  }

  const releases = listReleases(repo);
  const latest = latestNightly(releases);
  const inGap = releases.some(
    (release) =>
      !release.isDraft &&
      nightlyVersion(release.tagName) !== null &&
      Date.now() - Date.parse(release.publishedAt) < GAP_MS,
  );
  const status =
    (event === "schedule" || event === "push") && latest
      ? compareStatus(repo, latest.tagName, sha)
      : null;
  const decision = decideNightly({
    event,
    dryRun,
    paused,
    hasNightly: latest !== null,
    inGap,
    status,
  });

  const manifest = process.env.TSURU_NIGHTLY_MANIFEST ?? MANIFEST;
  const base = nextBaseVersion(manifestVersion(readFileSync(manifest, "utf8")));
  const meta = nightlyMeta(
    base,
    process.env.TSURU_NIGHTLY_DATE ?? utcToday(),
    runNumber,
    sha,
  );
  const previous = previousTag(releases);

  console.log(decision.reason);
  writeOutputs([
    ["run", String(decision.run)],
    ["reason", decision.reason],
    ["dry_run", String(dryRun)],
    ["version", meta.version],
    ["tag", meta.tag],
    ["name", meta.name],
    ["short_sha", meta.shortSha],
    ["previous_tag", previous],
    ["base_version", base],
  ]);
}

function apply(args: string[]) {
  const version = flag(args, "--version") ?? `v${manifestVersion(readFileSync(MANIFEST, "utf8"))}`;
  const clean = version.trim().replace(/^v/i, "");
  const expected = new RegExp(`^\\d+\\.\\d+\\.\\d+-nightly\\.\\d{8}\\.\\d+$`);
  if (!expected.test(clean)) throw new Error(`not a nightly version: ${version}`);
  const manifest = flag(args, "--manifest") ?? MANIFEST;
  writeFileSync(manifest, applyManifestVersion(readFileSync(manifest, "utf8"), clean));
  console.log(`${manifest}: version: "${clean}"`);
}

function assertOrder(args: string[]) {
  const tag = flag(args, "--tag");
  if (!tag) throw new Error("missing --tag");
  const repo = requireEnv("GITHUB_REPOSITORY");
  const candidate = nightlyVersion(tag);
  if (!candidate) throw new Error(`tag is not nightly: ${tag}`);
  const latest = latestNightly(listReleases(repo));
  const latestVersion = latest ? nightlyVersion(latest.tagName) : null;
  if (latest && latestVersion && compareNightlies(candidate, latestVersion) < 0) {
    throw new Error(`refusing to publish ${tag}: ${latest.tagName} is already newer`);
  }
  console.log(`order ok: ${tag}${latest ? ` after ${latest.tagName}` : ""}`);
}

function flag(args: string[], name: string): string | undefined {
  const index = args.indexOf(name);
  if (index === -1) return undefined;
  return args[index + 1];
}

function usage(): string {
  return [
    "Usage: bun scripts/nightly-release.ts <plan|apply|assert-order>",
    "  plan                                         read the Actions env and write outputs",
    "  apply --version <X.Y.Z-nightly.…>            write the version into app/package.blood",
    "  assert-order --tag <v…-nightly.…>            refuse publishing older than the last nightly",
  ].join("\n");
}

if (import.meta.main) {
  const [command, ...rest] = process.argv.slice(2);
  try {
    if (command === "plan") plan();
    else if (command === "apply") apply(rest);
    else if (command === "assert-order") assertOrder(rest);
    else {
      console.error(usage());
      process.exit(2);
    }
  } catch (error) {
    console.error(error instanceof Error ? error.message : String(error));
    process.exit(1);
  }
}
