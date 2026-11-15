# Changelog

All notable changes are recorded here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project follows [Semantic Versioning](https://semver.org/).

## [1.0.0] - 2026-11-15

First public release.

### Writing and organizing

- A distraction-free editor with a centered text column, bold and italic, a font and size of your choice, typewriter scrolling, and a full-screen focus mode.
- A manuscript tree of chapters and scenes with per-scene and per-chapter word counts, drag and drop reordering, and scene synopses.
- A codex for characters, places, and notes.
- Autosave five seconds after a change.
- Projects are plain folders: a `novel.json` manifest and one Markdown file per scene and codex entry.

### Revising

- Find and replace in the open scene or the whole manuscript, with case, whole-word, and regular-expression options, a results list, and an automatic snapshot of every scene that Replace All in Manuscript changes.
- Spell checking through Enchant, with suggestions, a per-project dictionary, and a dictionary chosen from the project language. Enchant is optional at build time.
- Scene snapshots: take, compare word by word, restore as one undoable edit, and delete.

### Exporting

- EPUB, PDF, DOCX, ODT, HTML, and Markdown, all sharing one book style: a serif face, 1.5 line spacing, indented paragraphs, a title page, chapters on new pages, and `* * *` scene breaks. PDF and DOCX carry page numbers.

### Other

- An About window that describes the features, the project file layout, the license, and the installed Qt and spell-checking backend.
- Released under the GNU General Public License, version 3 or later.

### Known limits

- Writing goals and an EPUB cover image are not included.
- The EPUB output has not been run through epubcheck, and the DOCX output has not been opened in Microsoft Word.
- Lists, block quotes, code, links, and images in a scene file are flattened to plain paragraphs when the scene is edited and saved.

[1.0.0]: https://github.com/FrostclawPlays/novelist/releases/tag/v1.0.0
