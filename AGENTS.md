# AGENTS.md

## Communication

- Respond in Russian; write code comments in English.
- SPEC, ReadMe and documentation should be in English
- Be direct and concise. Explain non-trivial decisions, relevant patterns and important assumptions.
- Clarify consequential ambiguity; identify unrelated technical debt without fixing it.

## Changes

- Understand the existing code and follow its architecture, conventions and dependencies.
- Implement the simplest complete solution. Include affected callers, tests and configuration.
- Preserve behavior unless the task requires a change. Avoid speculative abstractions, dependencies and unrelated refactoring or formatting.
- Remove code made unused by the change. Consider relevant edge cases, performance and operational risks.
- Use native agent planning for non-trivial work; do not create plan files unless requested.

## Context

- Start with `SPEC.md` for the project map and links to `specs/`; read only topics relevant to the task.
- Search paths and headings before loading whole documents. Follow references when needed and avoid repeatedly reading unchanged material.
- Specifications describe intended behavior, interfaces, constraints and useful reasons for decisions. Code shows implementation; tests provide evidence. Investigate conflicts rather than changing requirements to justify code.
- Read `README.md` for setup and usage. Keep project knowledge in `specs/`, not in these universal instructions.
- Update Changelog.

## Verification and documentation

- Run checks appropriate to the change. Prefer a regression test for bug fixes; test new non-trivial logic and changed shared helpers.
- Never claim verification without evidence. Report what changed, checks run, remaining risks and any checks that could not run, with their exact commands.
- Update affected specifications when behavior, interfaces or architectural constraints change. Update `README.md` for usage/setup changes and `SPEC.md` when the project map or documentation navigation changes.
- Keep one cohesive topic per specification; put useful rationale next to its requirement. Avoid duplicates, routine task summaries and speculative requirements. Historical alternatives remain in Git.
- Internal refactoring alone does not require documentation changes. Do not create empty documents or reorganize unrelated documentation.

## Safety and paid operations

- Never expose, remove or overwrite secrets or credentials without authorization. Protect user data and use recoverable file operations.
- Never run destructive tests against real data. Isolate application storage and settings; mock external services and real audio/MIDI output when sufficient.
- Follow relevant project safety constraints in `specs/`.
- Paid external API calls require explicit user approval for their purpose, provider and spending limit. Estimate the cost before asking; do not exceed the approved limit or reuse approval for unrelated calls.
- Prefer free or mocked alternatives. Never trigger paid operations as unintended side effects.
