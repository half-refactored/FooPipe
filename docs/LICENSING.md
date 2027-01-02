# Licensing Notes

## Project code

The project code in this repository is intended to be distributed under the MIT License unless a later requirement changes this decision.

## Upstream source reuse policy

When using code or algorithms from NewPipe or other projects, the following rules apply:

- determine the upstream license first
- confirm whether the code can legally be included in the project
- preserve attribution and copyright notices
- document all reused components in THIRD_PARTY_NOTICES.md
- avoid copying proprietary or GPL-only logic into a project that cannot satisfy those obligations

## Important caution

The project is not an official NewPipe application and must not use NewPipe branding or trademark elements. Reuse should be architectural and algorithmic, not a copy-paste import of protected code.

## Recommended practice

- prefer original native implementations for extraction logic
- keep vendor code isolated to clearly marked modules
- maintain a third-party inventory with purpose, source, and license
- explicitly document when a dependency is optional and non-essential
