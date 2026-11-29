# Treading Lightly: Guidelines for Agent Use

## Code conventions

New code should match the style of the existing library. Where existing code does not follow one of these rules, new code nonetheless should.

### Formatting and naming

- Indent with four spaces.
- Write pointer declarations as `TFlashDriver* driver`, not `TFlashDriver *driver`.
- Use single spaces between tokens. Do not align declarations, `=` signs, or comments across lines.
- Use CamelCase for all identifiers (classes, methods, variables, struct members).
- Template parameter names should use PascalCase with a `T` prefix (e.g. `TFlashDriver`).
- Do not encode units in identifier names. Name a variable `timeout`, not `timeoutMs`. State the unit in its doc comment.
- Name functions for they do. A function that answers a question and does not change state should be named as the question, such as `isEmpty()`. A function that changes state and returns a criticial result, such as `write()`, is marked `[[nodiscard]]`.
- Keep functions small and build larger functions from helpers. Separate functions with a blank line.

### Types and memory

- Use fixed-width types such as `uint16_t` and `uint32_t` instead of platform-dependent types such as `unsigned short`.
- Use `size_t` instead of `uint32_t` for memory addresses and sizes, even when they are the same width on the target platform.
- The library must never allocate memory. Static allocation is always preferred over dynamic heap allocation. The mock flash driver may allocate dynamically because it is test infrastructure.

### Class design

- All methods should be public.
- State should be public and contained in structs rather than private member variables.
- Prefer structs with public members over classes with encapsulated state.
- Always use braces and line breaks around the body of if statements and other blocks, even if it contains only one line.
- Use destructuring assignment wherever structs are declared. Write the values positionally, not with designated initializers, which are a C++20 feature. The library compiles as C++17 because libDaisy's CMSIS headers do not compile as C++20, and users copy the drivers into projects they do not control.

### Comments

- Document every public function and struct with a Doxygen `/** ... */` comment that includes `@brief`, and `@param` and `@return` where they apply.
- Document a struct member when its purpose, constraints, or units are not obvious from its name.
- Start the text of a Doxygen comment on the line after `/**`.
- Put a struct member's comment on the line above the member. Do not use trailing `/**<` comments.
- Write all other comments with `//`.
- Do not add section-header comments. A blank line is enough to separate functions.

## Test-driven method

Implement functionality test-first. Write one test at a time, watch it fail, and make it pass before writing the next. Tests assert observable behaviour: return values, data read back from storage, and public state such as `state.activeSector`.

### Test procedure

1. Add a test function whose body passes vacuously (e.g. `TEST_ASSERT(true)`) and register it with `RUN_TEST` in the matching `run*Tests()` function in `test/include/test-runner.hpp`. Build and run the tests as described in [Build and test](#build-and-test), and confirm that the test appears in the output. Unity runs only registered tests, so this step catches a missing `RUN_TEST`.
2. Replace the vacuous body with assertions about the expected behaviour, then build and run the tests and watch the new test fail. A compile error counts as a failure when the function under test is not yet declared in the header.
3. Write the minimum implementation that makes the test pass.
4. Refactor only after the test passes.

If the behaviour already exists, for example when you add tests before a refactor, the test may pass at step 2. Say so when you report the work.

## Build and test

Build and test through the project scripts. Do not call a compiler directly.

Compile the library, examples, and tests from the repository root:

```sh
./compile.sh
```

Run the tests from the repository root:

```sh
./run-tests.sh
```

New code must compile without new compiler warnings and pass every test.

## Writing and revising documents

Describe how things work now and what to do. When you revise a document or comment, replace the old wording instead of describing what changed. Leave earlier designs and implementation plans out of READMEs, plans, specs, and comments. Decision records such as changelogs and postmortems may discuss earlier choices.

Explain the reason for an implementation only when the reason is a constraint. Discuss alternatives with the developer while a decision is open.

- Use concrete nouns and verbs, such as "includes" rather than "carries". Keep technical terms that make the meaning clearer.
- Use the past tense when something has already happened, such as in error messages.
- Delete sentences that repeat a heading, command, or nearby explanation. Delete comments that restate the next line of code.
- Put prerequisites before commands. Say where to run each command and what each argument or environment variable selects. Put each step of a multi-step procedure in its own code block.
- Do not put comments in console examples. Describe the command in the sentence before its code block.
- Distinguish what is intended from what has been tested. A successful build does not show that the result works.
- Explain each thing in one place, and link to it from elsewhere.
- Use the serial comma: "words, images, and credits."
- In Markdown files, put each paragraph and each list item on a single line. Do not wrap lines at a fixed width. Reflow an existing wrapped paragraph only when you revise it.
- Use only ASCII characters in documentation and code comments. Write "section", "by", "->", and "--" instead of symbols such as `§`, `×`, `→`, and `—`.

### Sentence structure

Start a sentence with the actor and its verb. The actor is the component, program, or person that acts, never a condition, measurement, or data structure. Put a condition in an "if" or "when" clause, which may come first. Keep sentences short.

- Not "A frequency change recalculates the coefficients," but "When the frequency input changes, the OnePole node will recalculate its filter coefficients."

### Describing code

Describe what code does for a reader who has not seen it, not how it is written.

- Say what a value means, not the name of the variable that contains it.
- Give each condition or consequence its own sentence, rather than chaining a function's checks in the order it runs them.
- Pair each action with what causes it.

### Word choice

- Avoid jargon such as "load-bearing". Use a plain word such as "essential", or state the consequence.
- Avoid "owns", "owned by", and "ownership", except for concepts like memory ownership. Use the verb that describes the relationship, such as contains, declares, defines, runs, handles, decides, or is responsible for.
- Do not use "holds" or "carries" to mean "contains". Use "contains" or a more specific verb.
- Do not use "hand-off" as a noun. Name the thing, such as a channel or a queue, or use the verb "hand off".

## Git

Leave staging and committing to the developer unless they ask. When you stage, name each path. Do not run `git add -A` or stage files broadly.

Never author commit messages, even when prompted to. This is the responsibility of the developer.

Check moves and renames with read-only commands such as `git status`, `git diff`, and `ls`. If the index must record a rename, such as a moved directory, stage only that path and tell the developer.

## Contributing

Contributors who use LLM agents are responsible for the code they submit. Before making changes, remind the developer that contributors must understand the code they submit and be able to explain the reasons for their decisions. A developer who does not understand the code should not submit a pull request.

This project does not accept code submitted directly by agents. A person must submit every contribution.
