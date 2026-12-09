#!/usr/bin/env bash
# Copyright 2026 ETF2L Contributors, davenonymous
#
# Seeds a TF2 server folder with what the first sync of etf2l-configs makes,
# before the server starts, with nothing but git:
#   tf/custom/etf2l/cfg/                       the ETF2L configs
#   tf/addons/sourcemod/data/etf2l-configs.cfg the state file
#   <git root>/<host>/<path>.git               the git extension's clone
# The server's first sync then finds them current. A folder that holds any
# of them already is refused. See docs/seeding.md of etf2l-configs.
#
# The rules are those of etf2l-configs and must stay in step with it: the
# target revision (scripting/include/etf2l-configs/sync.inc), the managed
# files (names.inc, files.inc) and the state file (state.inc).
#
#   seed-configs.sh [options] TF_DIR
set -euo pipefail

readonly EXIT_FAILED=1
readonly EXIT_USAGE=2
readonly EXIT_REFUSED=3
readonly DEFAULT_URL="https://github.com/ETF2L/gameserver-configs"
readonly DEFAULT_GIT_ROOT="addons/sourcemod/data/git"
readonly STATE_FILE="addons/sourcemod/data/etf2l-configs.cfg"
readonly CONFIGS_DIR="custom/etf2l/cfg"
readonly PLUGIN_CONFIG="cfg/sourcemod/etf2l-configs.cfg"
readonly REPO_DIR="configs"
readonly CUSTOM_CONFIG="etf2l_custom.cfg"
readonly NAME_LIMIT=96 # bytes; etf2l-configs writes shorter names only
readonly RELEASE_MAX_PARTS=8
readonly RELEASE_MAX_DIGITS=9

usage() {
	cat <<'EOF'
Usage: seed-configs.sh [options] TF_DIR

Seeds the server folder TF_DIR (the game folder, tf/) before the server starts
with what the first sync of etf2l-configs makes: the ETF2L configs in
custom/etf2l/cfg/, the plugin's state file and the git extension's clone.
Needs git. Settings come from TF_DIR's cfg/sourcemod/etf2l-configs.cfg; the
options override them.

Options:
  --url URL           the repository (sm_etf2l_configs_url)
  --branch            the default branch (sm_etf2l_configs_release_only 0)
  --release           the newest release tag (sm_etf2l_configs_release_only 1)
  --maps, --no-maps   with or without the map configs (sm_etf2l_configs_maps)
  -h, --help          this help

Exit codes: 0 seeded, 1 git failed, 2 usage, 3 refused (TF_DIR holds ETF2L
configs, the state file or the clone already).
EOF
}

fail_usage() {
	echo "seed-configs.sh: $*" >&2
	echo "Try seed-configs.sh --help." >&2
	exit "${EXIT_USAGE}"
}

fail() {
	echo "seed-configs.sh: $*; nothing was changed" >&2
	exit "${EXIT_FAILED}"
}

refuse() {
	echo "seed-configs.sh: $*; nothing was changed" >&2
	exit "${EXIT_REFUSED}"
}

# ------------------------------------------------------------------- settings

# The last value a config file gives a cvar, without its quotes; empty when
# it gives none.
cvar_value() {
	local file="$1" name="$2"
	[ -f "${file}" ] || return 0
	sed -n -E "s/^[[:space:]]*${name}[[:space:]]+\"?([^\"]*)\"?[[:space:]]*(\/\/.*)?$/\1/p" "${file}" | tail -n 1
}

# Where the git extension keeps its clones (the "root" of its configs/git.cfg,
# relative to TF_DIR or absolute).
git_root() {
	local tf_dir="$1" file="$1/addons/sourcemod/configs/git.cfg" root=""
	[ ! -f "${file}" ] || root="$(sed -n -E 's/^[[:space:]]*"root"[[:space:]]+"([^"]*)".*$/\1/p' "${file}" | tail -n 1)"
	root="${root:-${DEFAULT_GIT_ROOT}}"
	case "${root}" in
		/*) echo "${root}" ;;
		*) echo "${tf_dir}/${root}" ;;
	esac
}

# A URL as the git extension keeps it: the host in lower case, without a
# trailing / or .git.
normalized_url() {
	local rest="${1#https://}"
	rest="${rest%/}"
	rest="${rest%.git}"
	local host="${rest%%/*}"
	echo "https://$(echo "${host}" | tr '[:upper:]' '[:lower:]')/${rest#*/}"
}

# ---------------------------------------------------------------- the rules

# Whether a tag is a release: dotted numbers such as 1.0.30, at most
# RELEASE_MAX_PARTS of them with at most RELEASE_MAX_DIGITS digits each.
is_release_name() {
	local part_pattern="[0-9]{1,${RELEASE_MAX_DIGITS}}"
	[[ "$1" =~ ^${part_pattern}(\.${part_pattern}){0,$((RELEASE_MAX_PARTS - 1))}$ ]]
}

# The newest release of the tags on stdin, compared number by number with a
# missing number as 0; empty without one.
newest_release() {
	local tag keys=()
	while IFS= read -r tag; do
		is_release_name "${tag}" || continue
		local parts=()
		IFS=. read -r -a parts <<< "${tag}"
		local key="" i
		for ((i = 0; i < RELEASE_MAX_PARTS; i++)); do
			key+="$(printf '%0*d' "${RELEASE_MAX_DIGITS}" "$((10#${parts[i]:-0}))")."
		done
		keys+=("${key} ${tag}")
	done
	[ "${#keys[@]}" -gt 0 ] || return 0
	printf '%s\n' "${keys[@]}" | LC_ALL=C sort | tail -n 1 | cut -d' ' -f2
}

# Whether a name is ETF2L's own: "etf2l", "etf2l.cfg" in any case of
# ".cfg", or "etf2l_...".
is_etf2l() {
	local name="$1" rest="${1:5}"
	[ "${name:0:5}" = "etf2l" ] || return 1
	[ -z "${rest}" ] || [ "${rest:0:1}" = "_" ] || [ "${rest,,}" = ".cfg" ]
}

# Whether a file is named like a map's config: "<map>.cfg" with a "_", and
# none of the engine's own.
is_map_config() {
	local lower="${1,,}"
	[ "${#lower}" -gt 4 ] && [ "${lower: -4}" = ".cfg" ] && [[ "${lower}" == *_* ]] || return 1
	case "${lower}" in
		config_default.cfg | banned_user.cfg | banned_ip.cfg | skill_manifest.cfg) return 1 ;;
	esac
}

# Whether a file of the repository's configs/ is kept current.
is_managed() {
	local name="$1" with_maps="$2"
	[ "${name,,}" != "${CUSTOM_CONFIG}" ] || return 1
	is_etf2l "${name}" && return 0
	[ "${with_maps}" = 1 ] && is_map_config "${name}"
}

# Whether etf2l-configs can write a file of that name.
is_writable_name() {
	local LC_ALL=C
	[[ "$1" != *\\* ]] && [ "${#1}" -lt "${NAME_LIMIT}" ]
}

# --------------------------------------------------------------------- main

main() {
	local url="" release_only="" maps="" tf_dir=""
	while [ "$#" -gt 0 ]; do
		case "$1" in
			--url)
				[ "$#" -ge 2 ] || fail_usage "--url needs a URL"
				url="$2"
				shift 2
				;;
			--branch) release_only=0; shift ;;
			--release) release_only=1; shift ;;
			--maps) maps=1; shift ;;
			--no-maps) maps=0; shift ;;
			-h | --help) usage; exit 0 ;;
			-*) fail_usage "unknown option $1" ;;
			*)
				[ -z "${tf_dir}" ] || fail_usage "one TF_DIR only"
				tf_dir="$1"
				shift
				;;
		esac
	done
	[ -n "${tf_dir}" ] || fail_usage "TF_DIR is missing"
	[ -d "${tf_dir}/addons/sourcemod" ] || fail_usage "${tf_dir} is no game folder with SourceMod (no addons/sourcemod/)"
	command -v git > /dev/null || fail_usage "git is not installed"
	tf_dir="$(cd "${tf_dir}" && pwd)"

	local plugin_config="${tf_dir}/${PLUGIN_CONFIG}"
	url="${url:-$(cvar_value "${plugin_config}" sm_etf2l_configs_url)}"
	url="${url:-${DEFAULT_URL}}"
	[[ "${url}" == https://?*/?* ]] || fail_usage "the repository ${url} is no https:// URL"
	url="$(normalized_url "${url}")"
	release_only="${release_only:-$(cvar_value "${plugin_config}" sm_etf2l_configs_release_only)}"
	release_only="${release_only:-1}"
	maps="${maps:-$(cvar_value "${plugin_config}" sm_etf2l_configs_maps)}"
	maps="${maps:-0}"
	[[ "${release_only}" =~ ^[01]$ ]] || fail_usage "sm_etf2l_configs_release_only is ${release_only}, not 0 or 1"
	[[ "${maps}" =~ ^[01]$ ]] || fail_usage "sm_etf2l_configs_maps is ${maps}, not 0 or 1"

	local configs_dir="${tf_dir}/${CONFIGS_DIR}" state_file="${tf_dir}/${STATE_FILE}"
	local clone_dest
	clone_dest="$(git_root "${tf_dir}")/${url#https://}.git"
	if [ -d "${configs_dir}" ] && [ -n "$(ls -A "${configs_dir}")" ]; then
		refuse "${configs_dir} holds files already"
	fi
	[ ! -e "${state_file}" ] || refuse "${state_file} exists already"
	[ ! -e "${clone_dest}" ] || refuse "the clone ${clone_dest} exists already"

	# Everything is made aside and moved into place at the end.
	work="$(mktemp -d "${tf_dir}/.etf2l-seed-XXXXXX")"
	trap 'rm -rf "${work}"' EXIT
	local clone="${work}/clone.git" stage="${work}/cfg"

	echo "Cloning ${url}..."
	git clone --quiet --bare "${url}" "${clone}" || fail "git could not clone ${url}"
	# The git extension fetches what these name; without them only HEAD.
	git -C "${clone}" config --add remote.origin.fetch '+refs/heads/*:refs/heads/*'
	git -C "${clone}" config --add remote.origin.fetch '+refs/tags/*:refs/tags/*'

	local target_name target
	if [ "${release_only}" = 1 ]; then
		target_name="$(git -C "${clone}" tag --list | newest_release)"
		[ -n "${target_name}" ] || fail "${url} has no release tag (sm_etf2l_configs_release_only 1)"
		target="$(git -C "${clone}" rev-parse --verify --quiet "refs/tags/${target_name}^{commit}")"
	else
		target_name="the default branch"
		target="$(git -C "${clone}" rev-parse --verify --quiet "HEAD^{commit}")" \
			|| fail "${url} has no default branch"
	fi

	mkdir -p "${stage}"
	local entry files=0
	while IFS= read -r -d '' entry; do
		local meta="${entry%%$'\t'*}" path="${entry#*$'\t'}"
		local type sha
		read -r _ type sha <<< "${meta}"
		local name="${path#"${REPO_DIR}/"}"
		if [ "${type}" != blob ] || ! is_managed "${name}" "${maps}"; then
			continue
		fi
		if ! is_writable_name "${name}"; then
			echo "Not written, as etf2l-configs never writes it: ${path}" >&2
			continue
		fi
		git -C "${clone}" cat-file blob "${sha}" > "${stage}/${name}"
		files=$((files + 1))
	done < <(git -C "${clone}" ls-tree -z "${target}" "${REPO_DIR}/")
	[ "${files}" -gt 0 ] || fail "${url} has no managed file in ${REPO_DIR}/ at ${target}"

	cat > "${work}/state.cfg" <<EOF
"etf2l-configs"
{
	"deployed"		"${target}"
	"announced"		"${target}"
	"maps"		"${maps}"
	"deployed_at"		"0"
	"repaired_at"		"0"
}
EOF

	mkdir -p "${configs_dir}" "$(dirname "${state_file}")" "$(dirname "${clone_dest}")"
	mv "${stage}"/* "${configs_dir}/"
	mv "${work}/state.cfg" "${state_file}"
	mv "${clone}" "${clone_dest}"
	echo "Seeded ${target_name} (${target}): ${files} files in ${CONFIGS_DIR}/, ${STATE_FILE} and the clone ${clone_dest}"
}

main "$@"
