# cli/

Command-line programs over `core/`. Only UI code lives here; anything
algorithmic belongs in `core/`.

## Programs

- **`reliefroute-cli`** — interactive text menu (proposal, Algorithm 1): load a
  sample folder, show load problems, run a method (A1–A5) or compare them all.
  Bad input is asked again (`InputReader`). One-shot mode:
  `./build/reliefroute-cli data/sample/motivating` loads, runs and prints the
  comparison without prompts.
- **`reliefroute-experiments`** — batch mode, no prompts: every method over the
  synthetic grid (`./build-release/reliefroute-experiments experiments/results/grid.csv 30`)
  or over scenario folders (`--folders out.csv <folder> ...`), one CSV row per
  (instance, method). See the README's Experiments section.

| Class | Role |
|-------|------|
| `MenuApp` | the menu loop and its screens |
| `InputReader` | validated integer / text input, re-prompts on bad input |
| `TablePrinter` | fixed-width allocation and comparison tables |
| `BatchRunner` | the experiments program: grid or folders → CSV, summary table |
