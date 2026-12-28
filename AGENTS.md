# Repository Guidelines

## Project Structure & Module Organization

The conversation module loads and validates JSON and tracks dialogue choices and traversal. Put public headers in `include/retronomicon/conversation/` and implementations in `src/conversation/`. The library and tests are defined in `src/CMakeLists.txt`. Keep rendering, input and sound in adapters outside the data module.

## Build, Test, and Development Commands

Run these commands from the workspace root.

```sh
cmake -S . -B build
cmake --build build --target retronomicon-conversation-tests conversation-console
./build/bin/conversation-console
```

The module links against `retronomicon` and `nlohmann_json::nlohmann_json`.

## Coding Style & Naming Conventions

Use C++17 and lowercase snake case filenames such as `conversation_loader.cpp`. Use PascalCase for types and lower camelCase for functions and variables, for example `ConversationLoader::loadFromString`.

## Testing Guidelines

Add Catch2 cases in `tests/test_conversation_loader.cpp` for parsing, validation, choice transitions and actions. Check the console traversal when changing assets.

## Commit & Pull Request Guidelines

Use short imperative commit messages such as `fix conversation loader` or `add speaker expressions`. PRs should include changed conversation JSON shape, affected asset paths, and the command used for verification.
