# C++ Final Project Requirements

## Project

- Build a demonstrable workflow with **4–6 user operations** (for example: create/load, search/calculate, update, save/reload).
- Use fictional data. Suggested topics include equipment loans, inventory, expenses, seat booking, board games, and grade records. A similar-scope topic may need approval.
- Work in a team of 2–3. Working alone requires instructor approval based on the midterm evaluation; contact the TAs.

## Technical and design requirements

- Use **C++11**, Windows g++, and offline-compatible tools. A command-line program can earn full marks.
- Design at least **two collaborating classes**. Give each class clear responsibilities and implement interactions between them.
- Use constructors to establish valid initial state; keep data appropriately encapsulated; explain object ownership and lifetime. Use inheritance when it fits.
- Demonstrate state changes and rejection behavior. A rejected operation must leave state unchanged.
- Make the project reproducible: another user must be able to rebuild it and repeat its tests.

## Testing

- Include at least **five test cases**, covering initialization, boundary behavior, invalid input, rejection without state change, and save/restart/reload.
- For each case, record starting state, input, expected result, actual result, and pass/fail.

## Help and source disclosure

- Test AI suggestions adopted during development. During implementation, AI completion and help from others are allowed.
- Record the team member, task or file, help/tool/source used, and how the contribution was checked. Cite external code and state explicitly if no AI was used.

## Presentation and submission

- Give a **10–15 minute team demo** showing a complete workflow, test cases, and results; be prepared for in-class questions.
- Submit one team package containing:
  1. Source and data files.
  2. README with build and run instructions.
  3. Class diagram or responsibility table.
  4. Test results.
  5. AI-use and other-source record.
  6. Presentation slides.
- Each student submits a one-page individual contribution containing handwritten pseudocode for their implemented parts and a peer-review contribution.

## Grading (100 marks)

- Team (60): functionality 20; OOP and C++ design 20; testing and reproducibility documentation 20.
- Individual (40): live software demo 10; in-class questions 10; individual and peer-review contributions 20.
