#!/usr/bin/env python3
# Copyright 2026 ETF2L Contributors, davenonymous
"""Updates the pinned dependencies of .github/workflows/ci.yml to their latest releases.

It updates, in place:

- DEPENDENCIES: each extension's latest GitHub release, its asset (the old
  asset's name with the new tag) and the asset's SHA-256;
- SMRUNNER_VERSION and the commits of the sm-runner setup and test actions:
  smrunner's latest release;
- SOURCEMOD_DROP and SOURCEMOD_SHA256: the newest build of the same SourceMod
  branch;
- PERL_MODULES: every module pinned with @ to its latest version on CPAN
  (minimum versions with ~ stay).

It writes a Markdown summary of the changes for the pull request to the file
given with --summary. GITHUB_TOKEN, when set, authenticates the GitHub API
requests. Any dependency it cannot resolve stops it with an error.

usage: update-dependencies.py [--workflow FILE] --summary FILE
"""

import argparse
import hashlib
import json
import os
import re
import sys
import urllib.request
from dataclasses import dataclass
from pathlib import Path

SMRUNNER_REPOSITORY = "davenonymous/sm-runner"
SOURCEMOD_DROPS = "https://sm.alliedmods.net/smdrop"
METACPAN = "https://fastapi.metacpan.org/v1/download_url"


class UpdateError(Exception):
	"""A dependency whose latest version cannot be resolved."""


@dataclass(frozen=True)
class Change:
	name: str
	old: str
	new: str


def fetch(url: str) -> bytes:
	headers = {"User-Agent": "etf2l-plugins-dependency-updates"}
	token = os.environ.get("GITHUB_TOKEN", "")
	if token and url.startswith("https://api.github.com/"):
		headers["Authorization"] = f"Bearer {token}"
	with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=60) as response:
		return response.read()


def github(path: str) -> dict:
	return json.loads(fetch(f"https://api.github.com/{path}"))


def sha256_of(url: str) -> str:
	return hashlib.sha256(fetch(url)).hexdigest()


def latest_release(repository: str) -> dict:
	return github(f"repos/{repository}/releases/latest")


def block(text: str, name: str) -> re.Match:
	"""The lines of the block scalar or folded value of the env entry NAME."""
	match = re.search(rf"^  {name}: [|>]-?\n((?:    .*\n)+)", text, re.MULTILINE)
	if match is None:
		raise UpdateError(f"no env entry {name} in the workflow")
	return match


def renamed_asset(asset: str, old_tag: str, new_tag: str) -> str:
	"""The asset's name with the new tag, with or without its leading v."""
	if old_tag in asset:
		return asset.replace(old_tag, new_tag)
	old_version, new_version = old_tag.removeprefix("v"), new_tag.removeprefix("v")
	if old_version in asset:
		return asset.replace(old_version, new_version)
	raise UpdateError(f"asset {asset} names neither {old_tag} nor {old_version}")


def update_extensions(text: str) -> tuple[str, list[Change]]:
	match = block(text, "DEPENDENCIES")
	lines, changes = [], []
	for line in match.group(1).splitlines():
		name, repository, tag, asset, _sha256 = line.split()
		release = latest_release(repository)
		new_tag = release["tag_name"]
		if new_tag == tag:
			lines.append(line)
			continue
		new_asset = renamed_asset(asset, tag, new_tag)
		urls = {item["name"]: item["browser_download_url"] for item in release["assets"]}
		if new_asset not in urls:
			raise UpdateError(f"{repository} {new_tag} has no asset {new_asset}")
		lines.append(f"    {name} {repository} {new_tag} {new_asset} {sha256_of(urls[new_asset])}")
		changes.append(Change(name, tag, new_tag))
	updated = "".join(f"{line}\n" for line in lines)
	return text[:match.start(1)] + updated + text[match.end(1):], changes


def update_smrunner(text: str) -> tuple[str, list[Change]]:
	match = re.search(r"^  SMRUNNER_VERSION: (\S+)$", text, re.MULTILINE)
	if match is None:
		raise UpdateError("no env entry SMRUNNER_VERSION in the workflow")
	tag = latest_release(SMRUNNER_REPOSITORY)["tag_name"]
	version = tag.removeprefix("v")
	if version == match.group(1):
		return text, []
	commit = github(f"repos/{SMRUNNER_REPOSITORY}/commits/{tag}")["sha"]
	updated = text[:match.start(1)] + version + text[match.end(1):]
	pin = rf"({re.escape(SMRUNNER_REPOSITORY)}/(?:setup|test))@[0-9a-f]{{40}} # v\S+"
	updated, count = re.subn(pin, rf"\1@{commit} # {tag}", updated)
	if count == 0:
		raise UpdateError(f"no step uses an action of {SMRUNNER_REPOSITORY} at a commit")
	return updated, [Change("smrunner", match.group(1), version)]


def update_sourcemod(text: str) -> tuple[str, list[Change]]:
	match = re.search(rf"^  SOURCEMOD_DROP: {re.escape(SOURCEMOD_DROPS)}/([\d.]+)/(\S+)$", text, re.MULTILINE)
	if match is None:
		raise UpdateError("no env entry SOURCEMOD_DROP of sm.alliedmods.net in the workflow")
	branch, package = match.groups()
	latest = fetch(f"{SOURCEMOD_DROPS}/{branch}/sourcemod-latest-linux").decode().strip()
	if not re.fullmatch(r"sourcemod-[\w.+-]+-linux\.tar\.gz", latest):
		raise UpdateError(f"the latest SourceMod {branch} build has an unexpected name: {latest!r}")
	if latest == package:
		return text, []
	url = f"{SOURCEMOD_DROPS}/{branch}/{latest}"
	updated = text[:match.start(2)] + latest + text[match.end(2):]
	updated, count = re.subn(r"^(  SOURCEMOD_SHA256: )[0-9a-f]{64}$", rf"\g<1>{sha256_of(url)}", updated,
	                         flags=re.MULTILINE)
	if count != 1:
		raise UpdateError("no env entry SOURCEMOD_SHA256 in the workflow")
	return updated, [Change("SourceMod", package, latest)]


def latest_module_version(module: str) -> str:
	return json.loads(fetch(f"{METACPAN}/{module}"))["version"]


def update_perl_modules(text: str) -> tuple[str, list[Change]]:
	match = block(text, "PERL_MODULES")
	changes = []

	def pinned(token: re.Match) -> str:
		module, version = token.group(1), token.group(2)
		latest = latest_module_version(module)
		if latest != version:
			changes.append(Change(module, version, latest))
		return f"{module}@{latest}"

	updated = re.sub(r"([\w:]+)@(\S+)", pinned, match.group(1))
	return text[:match.start(1)] + updated + text[match.end(1):], changes


def summary(changes: list[Change]) -> str:
	if not changes:
		return "Every pinned dependency is at its latest release.\n"
	rows = "".join(f"| {change.name} | {change.old} | {change.new} |\n" for change in changes)
	return ("Updates the pinned dependencies of `.github/workflows/ci.yml` to their latest releases.\n\n"
	        f"| Dependency | From | To |\n|---|---|---|\n{rows}")


def main() -> int:
	parser = argparse.ArgumentParser(description="Update the pinned dependencies of the CI workflow.")
	parser.add_argument("--workflow", type=Path, default=Path(".github/workflows/ci.yml"))
	parser.add_argument("--summary", type=Path, required=True)
	arguments = parser.parse_args()

	text = arguments.workflow.read_text()
	changes = []
	for update in (update_extensions, update_smrunner, update_sourcemod, update_perl_modules):
		text, found = update(text)
		changes += found
	arguments.workflow.write_text(text)
	arguments.summary.write_text(summary(changes))
	print(summary(changes), end="")
	return 0


if __name__ == "__main__":
	try:
		sys.exit(main())
	except (UpdateError, OSError, KeyError, ValueError) as error:
		print(f"::error::update-dependencies: {error}", file=sys.stderr)
		sys.exit(1)
