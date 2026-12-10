# etf2l-preflight: required plugins

A league's rules can depend on plugins, such as an exploit fix or a pause plugin. The required
plugins check blocks the ready-up while a plugin of the list `cfg/etf2l_plugins.txt` is not
running, or runs in a version the list does not allow.

## The list

```
// plugin            versions
etf2l-pause.smx      >=0.9.0
tf2-comp-fixes.smx   >=1.16.0 <2.0.0   // 2.x changes the defaults
afk.smx
```

- One line per plugin: its file name, then up to four version conditions, separated by spaces.
  `.smx` may be left out. Names are case-sensitive.
- A condition is `>=`, `>`, `<=`, `<` or `=`, directly followed by a version: `>=1.16.0`, not
  `>= 1.16.0`. The version must meet all conditions of its line.
- A line without conditions accepts every version.


## Versions

The plugin's version is the one `sm plugins list` shows. Versions are compared number by number:
up to four numbers between dots, missing ones count as 0, and anything after the numbers is
ignored.

| Plugin's version | Condition | Met |
|---|---|---|
| `1.16` | `=1.16.0` | yes |
| `1.9.2` | `>=1.16.0` | no: 9 is less than 16 |
| `1.16.0-beta` | `>=1.16.0` | yes: counts as `1.16.0` |
| `dev`, `v1.2.3` | `>=0.1` | no: a version that does not start with a number meets no condition |
