# Agent project rules (applies to all projects made from this template)

This file defines project-wide constraints and conventions so humans and AI agents make consistent changes.

## Coding conventions

- **Naming**: Follow Google C++ Style Guide naming conventions.
- **Headers**: Use **`.hpp`** for header files (not `.h`).
- **Design**: Prefer SOLID design principles (especially single responsibility, explicit dependencies, and testable boundaries).

## Project structure (expected)

- **Public headers**: `include/`
- **Implementation**: `src/`
- **Tests**: `tests/` (if present)

## Dependencies

- **Package manager**: Use **vcpkg (manifest mode)** for third-party dependencies.
- **Where to declare deps**: `vcpkg.json`
- **Guideline**: Prefer adding dependencies via vcpkg rather than vendoring libraries.

## Change guidelines

- Keep changes small and spec-driven: update docs/spec first if behavior changes.
- Preserve existing formatting and patterns in the repo.
- Prefer readable, maintainable code over cleverness.

