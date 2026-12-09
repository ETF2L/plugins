#!/usr/bin/env bash
# Copyright 2026 ETF2L Contributors, davenonymous
#
# Tests of seed/seed-configs.sh against a repository the test makes with
# git, which the script reaches at https://example.org/etf2l/configs through
# url.<base>.insteadOf of a git config of the test's own. Each test seeds a
# fresh server folder. Needs bash and git; prints one line per test and
# exits 1 when one failed.
#
#   bash tests/test_seed_configs.sh
set -uo pipefail

SCRIPT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/seed/seed-configs.sh"
readonly SCRIPT
readonly URL="https://example.org/etf2l/configs"
readonly LONG_NAME="etf2l_a_config_whose_name_is_far_too_long_to_be_written_by_the_plugin_into_its_lists_of_names.cfg"

work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT
export GIT_CONFIG_GLOBAL="${work}/gitconfig" GIT_CONFIG_NOSYSTEM=1
git config --global user.name "seed test"
git config --global user.email "seed@example.org"
git config --global init.defaultBranch master
git config --global url."file://${work}/remote/".insteadOf "https://example.org/"

failures=0
current=""
check() {
	local message="$1"
	shift
	if ! "$@"; then
		echo "  failed: ${message}"
		failures=$((failures + 1))
		current="failed"
	fi
}

# ---------------------------------------------------------------- fixture

# configs/ with each kind of name, in three versions: 1.0.9 and the annotated
# 1.0.2 at version 1, 1.0.10 at version 2, HEAD (and the tag v1.0.30, no
# release) at version 3.
make_repository() {
	local source="${work}/source"
	git init --quiet "${source}"
	mkdir -p "${source}/configs/sub"
	local version
	for version in 1 2 3; do
		local name
		for name in etf2l.cfg etf2l_6v6.cfg etf2l_whitelist_6v6.txt etf2l_custom.cfg ETF2L_upper.cfg etf2lx.cfg \
			cp_badlands.cfg server.cfg config_default.cfg "etf2l_bad\\name.cfg" "${LONG_NAME}" sub/etf2l_sub.cfg; do
			echo "// ${name}, version ${version}" > "${source}/configs/${name}"
		done
		echo "readme ${version}" > "${source}/README.md"
		git -C "${source}" add -A
		git -C "${source}" commit --quiet -m "version ${version}"
		case "${version}" in
			1)
				git -C "${source}" tag 1.0.9
				git -C "${source}" tag -a -m "an annotated release" 1.0.2
				;;
			2) git -C "${source}" tag 1.0.10 ;;
			3) git -C "${source}" tag v1.0.30 ;;
		esac
	done
	mkdir -p "${work}/remote/etf2l"
	git clone --quiet --bare "${source}" "${work}/remote/etf2l/configs.git"
}

sha_of() {
	git -C "${work}/remote/etf2l/configs.git" rev-parse "$1^{commit}"
}

# A server folder with SourceMod and nothing of etf2l-configs, whose plugin
# config names the test's repository.
new_server() {
	local tf="${work}/servers/$1/tf"
	mkdir -p "${tf}/addons/sourcemod" "${tf}/cfg/sourcemod"
	echo "sm_etf2l_configs_url \"${URL}\"" > "${tf}/cfg/sourcemod/etf2l-configs.cfg"
	echo "${tf}"
}

seed() {
	bash "${SCRIPT}" "$@" > "${work}/output" 2>&1
}

deployed_names() {
	find "$1/custom/etf2l/cfg" -mindepth 1 -maxdepth 1 -printf '%f\n' | LC_ALL=C sort | tr '\n' ' '
}

state_value() {
	sed -n -E "s/^[[:space:]]*\"$2\"[[:space:]]+\"([^\"]*)\".*$/\1/p" "$1/addons/sourcemod/data/etf2l-configs.cfg"
}

has_content() {
	[ "$(cat "$1")" = "$2" ]
}

# ------------------------------------------------------------------ tests

test_newest_release_is_seeded() {
	local tf
	tf="$(new_server release)"
	check "it succeeds" seed "${tf}"
	check "1.0.10 is newer than 1.0.9 and 1.0.2" has_content "${tf}/custom/etf2l/cfg/etf2l.cfg" "// etf2l.cfg, version 2"
	check "the state file names its commit" [ "$(state_value "${tf}" deployed)" = "$(sha_of 1.0.10)" ]
	check "as announced" [ "$(state_value "${tf}" announced)" = "$(sha_of 1.0.10)" ]
	check "without the map configs" [ "$(state_value "${tf}" maps)" = 0 ]
	check "the times are 0" [ "$(state_value "${tf}" deployed_at)$(state_value "${tf}" repaired_at)" = 00 ]
}

test_only_managed_files_are_written() {
	local tf
	tf="$(new_server managed)"
	seed "${tf}"
	check "ETF2L's own files, and no custom config, no other names, no subdirectory" \
		[ "$(deployed_names "${tf}")" = "etf2l.cfg etf2l_6v6.cfg etf2l_whitelist_6v6.txt " ]
	check "names etf2l-configs never writes are told" grep -qF "Not written" "${work}/output"
}

test_map_configs_come_with_maps() {
	local tf
	tf="$(new_server maps)"
	check "it succeeds" seed --maps "${tf}"
	check "every <name>_<name>.cfg, not the game's own" [ "$(deployed_names "${tf}")" \
		= "ETF2L_upper.cfg cp_badlands.cfg etf2l.cfg etf2l_6v6.cfg etf2l_whitelist_6v6.txt " ]
	check "the state file says so" [ "$(state_value "${tf}" maps)" = 1 ]
}

test_branch_seeds_the_default_branch() {
	local tf
	tf="$(new_server branch)"
	check "it succeeds" seed --branch "${tf}"
	check "HEAD's version" has_content "${tf}/custom/etf2l/cfg/etf2l.cfg" "// etf2l.cfg, version 3"
	check "the state file names HEAD" [ "$(state_value "${tf}" deployed)" = "$(sha_of HEAD)" ]
}

test_settings_come_from_the_servers_config() {
	local tf
	tf="$(new_server config)"
	printf '%s\n' 'sm_etf2l_configs_release_only "0"' 'sm_etf2l_configs_maps 1' >> "${tf}/cfg/sourcemod/etf2l-configs.cfg"
	check "it succeeds" seed "${tf}"
	check "the default branch of the config" has_content "${tf}/custom/etf2l/cfg/etf2l.cfg" "// etf2l.cfg, version 3"
	check "the map configs of the config" [ -f "${tf}/custom/etf2l/cfg/cp_badlands.cfg" ]
}

test_options_override_the_servers_config() {
	local tf
	tf="$(new_server override)"
	printf '%s\n' 'sm_etf2l_configs_url "https://example.org/nowhere"' 'sm_etf2l_configs_release_only 0' \
		> "${tf}/cfg/sourcemod/etf2l-configs.cfg"
	check "it succeeds" seed --url "${URL}" --release "${tf}"
	check "the newest release" has_content "${tf}/custom/etf2l/cfg/etf2l.cfg" "// etf2l.cfg, version 2"
}

test_clone_is_the_git_extensions() {
	local tf
	tf="$(new_server clone)"
	check "it succeeds" seed --url "https://Example.org/etf2l/configs.git/" "${tf}"
	local clone="${tf}/addons/sourcemod/data/git/example.org/etf2l/configs.git"
	check "the clone is where the git extension keeps it" [ -f "${clone}/HEAD" ]
	check "bare" [ "$(git -C "${clone}" config core.bare)" = true ]
	check "with the normalized URL" [ "$(git -C "${clone}" config remote.origin.url)" = "${URL}" ]
	check "with the git extension's refspecs" [ "$(git -C "${clone}" config --get-all remote.origin.fetch | tr '\n' ' ')" \
		= "+refs/heads/*:refs/heads/* +refs/tags/*:refs/tags/* " ]
	check "with every tag" [ "$(git -C "${clone}" tag | wc -l)" -eq 4 ]
	check "no work folder is left" [ -z "$(find "${tf}" -maxdepth 1 -name '.etf2l-seed-*')" ]
}

test_clone_follows_the_git_root() {
	local tf
	tf="$(new_server root)"
	mkdir -p "${tf}/addons/sourcemod/configs"
	printf '"Git"\n{\n\t"root"\t\t"shared/git"\n}\n' > "${tf}/addons/sourcemod/configs/git.cfg"
	check "it succeeds" seed "${tf}"
	check "the clone is below the root" [ -f "${tf}/shared/git/example.org/etf2l/configs.git/HEAD" ]
}

test_a_seeded_server_is_refused() {
	local tf
	tf="$(new_server refused)"
	mkdir -p "${tf}/custom/etf2l"
	check "an empty custom/etf2l/ is seeded" seed "${tf}"
	seed "${tf}"
	check "a second seed is refused" [ "$?" -eq 3 ]
	rm -rf "${tf}/custom/etf2l/cfg"
	seed "${tf}"
	check "a state file alone is refused" [ "$?" -eq 3 ]
	rm "${tf}/addons/sourcemod/data/etf2l-configs.cfg"
	seed "${tf}"
	check "a clone alone is refused" [ "$?" -eq 3 ]
	check "and nothing is written" [ ! -e "${tf}/custom/etf2l/cfg" ]
}

test_a_repository_without_release_changes_nothing() {
	local tf
	tf="$(new_server norelease)"
	git clone --quiet --bare "${work}/remote/etf2l/configs.git" "${work}/remote/etf2l/norelease.git"
	git -C "${work}/remote/etf2l/norelease.git" tag -d 1.0.2 1.0.9 1.0.10 > /dev/null
	seed --url "https://example.org/etf2l/norelease" "${tf}"
	check "it fails" [ "$?" -eq 1 ]
	check "it says why" grep -qF "has no release tag" "${work}/output"
	check "nothing is left" [ -z "$(find "${tf}" -mindepth 1 -not -path "${tf}/addons*" -not -path "${tf}/cfg*")" ]
	check "not even below addons/sourcemod/" [ -z "$(ls -A "${tf}/addons/sourcemod")" ]
}

test_wrong_command_lines_are_usage_errors() {
	local tf
	tf="$(new_server usage)"
	seed --what "${tf}"
	check "an unknown option" [ "$?" -eq 2 ]
	seed --url "git@example.org:etf2l/configs" "${tf}"
	check "a URL that is no https://" [ "$?" -eq 2 ]
	seed "${work}/servers/none"
	check "no game folder" [ "$?" -eq 2 ]
}

# ------------------------------------------------------------------- run

make_repository
# In the order of this file.
while IFS= read -r test; do
	current=""
	"${test}"
	echo "$([ -z "${current}" ] && echo ok || echo "not ok") - ${test#test_}"
done < <(grep -oE '^test_[a-z_]+' "${BASH_SOURCE[0]}")
[ "${failures}" -eq 0 ] || { echo "${failures} checks failed"; exit 1; }
