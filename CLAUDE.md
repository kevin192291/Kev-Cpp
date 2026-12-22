# Kev-C++ — notes for Claude (and humans)

A Dev-C++-style IDE for Linux (GTK 4 / gtkmm 4.10, C++20). C++ projects build with **CMake + g++**,
C projects with **Make + gcc**, TypeScript projects are served by a Node dev server on **port 5465**.
See README.md for features and keys; docs/PLAN.md is the original plan the code was built from.
The project is called Kev-C++ (Kev-Cpp in file and repo names), never Dev-K++.

## Build & test

```sh
cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build   # 356 tests
./install.sh    # Release build in build/release → ~/.local, updates the copy in the applications menu
```

`install.sh` patches the installed launcher's Exec to prepend node's directory when node isn't in a
standard bin dir (nvm): menu launches get the session PATH, where `node` is Ubuntu's v18, which is too
old for typescript-language-server 5 and Vite 7. A plain `cmake --install` overwrites the launcher
without that, and file managers, panels or a dev build don't use the launcher at all, so `Application`
also fixes PATH at startup (`terminalLikePath`): the newest nvm/fnm/Volta/asdf/mise/n node goes first
when PATH's node is missing or older than 20, and pnpm's and bun's folders are appended.

Both installers register `.kevc` as `application/x-kevcpp-project` (`data/org.kevcpp.KevCpp.mime.xml`; the
launcher's `MimeType` line opens it), so a double-click opens the project. It's registered as a handler,
not written to mimeapps.list, so an "Open with" choice of the user's own wins. Its icon is the logo; the
`generic-icon` line is what makes Nemo show it (the desktop theme's blank page won otherwise).

Tests: GoogleTest for `src/core` (headless, includes real cmake/g++/make/gcc/gdb/tsc/git runs) plus
`node --test tools/devserver/devserver.test.mjs` (registered in ctest). Everything GTK-dependent is
verified by driving the real app (see "GUI testing").

## Layout

- `src/core/` — **no GTK**; all unit-tested. Project model (`.kevc` JSON), `ManagedBlock` (the
  marker-delimited block we own inside CMakeLists.txt/Makefile), `BuildFiles` (CMake/Make generators,
  compile_commands.json for C), `BuildPlan` (commands per action/config), `Diagnostics` (gcc/ld/CMake/
  make/tsc output parser, a diagnostic as text for the clipboard), `Packages` (catalog, pkg-config,
  FetchContent target detection, installed CMake packages, how a project links SFML), `Lsp`
  (framing, URIs, UTF-16 columns, markdown→Pango), `Mi` (GDB/MI parser, expression-under-cursor),
  `Breakpoints` (the breakpoint kinds, their saved form, gdb dprintf and js-debug logpoint messages,
  JavaScript watch traps), `ProcessTree` (a process's descendants from /proc),
  `Icons` (which kevc-* icon a file, LSP symbol/completion kind or gdb type gets), `RecentProjects`
  (the Welcome tab's recent and pinned folders, in settings under /recent), `GitStatus` (`git status`,
  `ls-files` and `log HEAD --not --remotes` → each file's and folder's mark in the Project tab), `Settings`
  (`~/.config/kev-cpp/settings.json`), `ToolLocator` (PATH, node_modules/.bin, `/opt/st/stm32cube*`),
  `ProjectKinds` (per-kind traits, `ProjectTools`: which tools what's open uses and so what shows, toolbar/panel
  visibility per profile, Toolchain Info's list for a project), `WebProject` (package.json
  flavour, package manager, Vite/svelte-check/sv commands), `SvelteKit` (routes, exports, load keys,
  data flow, `$env` report), `Dap` (js-debug launch configs, DAP replies), `TestReport` (Vitest/
  Playwright JSON), `WebReports` (OTLP spans → waterfall, npm outdated/audit), `UiDocument` (GtkBuilder
  `.ui` model that writes untouched text back verbatim, plus the designer's preview copy), `UiEdit`
  (the designer's catalog of container slots; placing, moving, wrapping, removing objects; signals),
  `UiCodegen` (gtkmm/C code and Blueprint from a design; Go to handler stubs), `FileOps` (the Project
  tab's rename/move checks, where open files go after a move), `Search` (project file listing, Go to
  File fuzzy ranking, Find in Files matching and replacing, include filters, result previews),
  `ProjectState` (breakpoints, watches and a web folder's look, per project, in
  `$XDG_STATE_HOME/kev-cpp/projects.json`), `EditorFont` (the editors' font in settings under
  /editor/font, its CSS, the size steps, the Style list's faces), `NpmPackages` (version rules in
  words, text-preserving package.json edits, .npmrc registries), `CppStyle` (the C/C++ layout kept while typing, and the same as
  a .clang-format), `Format` (Auto Format: which tool formats a file, LSP TextEdits, the small edits
  between old and new text, the nearest .clang-format, the project's prettier), `Comments` (Toggle
  Comment: a file's comment style, the script/style sections of HTML and Svelte, the edits), `Servers`
  (Running Servers: listening sockets from /proc/net/tcp(6) and the processes holding them, command
  summaries, the HTTP probe), `QuickFix` (Show Possible Fixes: the unknown name in a compiler
  message, the names a header declares, `#include` spellings, the HeaderIndex cache, a server's code
  actions), `Boilerplate` (the Boilerplate menu: snippet folders merged into a tree, headers,
  placeholders, indentation, which files a snippet fits, missing #includes, the installed SFML's
  snippets, Save Selection's path, a project's own languages first), `Tabs` (which editor tabs each
  Close choice of the tabs' right-click menu closes, the unsaved-changes question), `CustomButtons` (Tools → Custom
  Buttons: the model saved in the .kevc, a button's text from its command, the dialog's rows, `/bin/sh -c`),
  `DockLayout` (the bottom dock's height, which dock tabs keep their names when they don't all fit, where a reopened
  panel's tab goes), `StatusText` (the status bar's wording: "1 error", Ln/Col, the project chip).
- `src/app/` — `Application` (startup, toolchain check, accelerators, CSS, icon, the splash), `MainWindow`
  (everything wired together: actions, build/run, debugging, IntelliSense, dev server; its frame and
  menus are `MainWindow.ui`; MainWindowBoilerplate.cpp holds the Boilerplate menu's side,
  MainWindowCustomButtons.cpp the custom buttons).
- `src/editor/` EditorTab (GtkSourceView; breakpoints = source marks), CppIndenter (the
  GtkSourceIndenter for C/C++ files, using core/CppStyle), CodeFormatter (Edit → Auto Format),
  ProjectTree (with Go to File search, context menu, drag and drop), SymbolsPanel, and DocumentPage,
  the interface MainWindow saves, closes and moves editor-area pages through.
- `src/designer/` DesignerPage: the GTK designer's page for `.ui` files (preview, outline, properties,
  signals, XML); DesignerEditing.cpp holds its palette, drag and drop, clipboard and context menu;
  DesignerCode.cpp its Code menu, regeneration on save and Go to handler;
  DesignerTypes (GType lookups, the catalog from `data/designer/catalog.json` in the GResource).
- `src/lsp/` LspClient (JSON-RPC over stdio), LspManager (documents ↔ servers), LspBridges
  (GObject completion/hover providers for GtkSourceView, written in C style).
- `src/debug/` GdbSession (MI process), DebugController (session state), DebugViews (VarNode tree),
  DebugPanel (Locals, Call Stack, Breakpoints, GDB Console), WatchPanel, DebugHover (hover
  provider); for web projects DapClient (one DAP session over TCP), JsDebugger (js-debug server +
  root/child sessions) and DapViews (DapVarNode).
- `src/process/` ManagedProcess (long-running child: own process group, PR_SET_PDEATHSIG, stdin pipe,
  line output; Vite, the dev server, js-debug, the OTLP collector; stopping it signals the group and
  every descendant that left it), Capture (run + collect stdout; a form that feeds stdin, for prettier),
  BackgroundJob (one worker thread at a time, results posted to the main loop, cancelled and joined
  before a new one starts or its owner goes; used by the searches) and FileManager (the desktop's
  file manager over D-Bus, for Open Containing Folder).
- `src/build/` BuildRunner (sequential subprocesses, line streaming), CompilerPanel, CompileLog.
- `src/terminal/` TerminalPane (the Run and Terminal tabs: a VteTerminal running the shell or a
  program, one child at a time).
- `src/ui/` Dialogs (promptText/askChoice/showError/showInfo on MessageDialog, Kev-C++'s one message
  box; closeOnEscape, deleteWhenHidden), AboutWindow, CustomButtonsDialog (Tools → Custom Buttons),
  PreferencesDialog (View → Preferences: the
  editors' font), ToolchainWindow, ServersWindow (Tools → Running Servers), NewProjectDialog, ProjectOptionsDialog (compiler/linker/packages), DockManager (panels docked
  bottom/right/floating or closed, tab names that give way to icons, the bottom dock's height; layout in
  `~/.config/kev-cpp/layout.json`), IconWidgets (TaskButton: makes a
  designed button show Stop while its task runs; icon tab labels), QuickSearch (the menu bar's search field), SearchPanel (the left dock's Search
  tab: Find in Files), SearchMarkup (their shared highlighting), NpmPackagesDialog (a web project's
  Project → Packages), SplashWindow (start-up splash), WelcomePage (the Welcome tab), DevServerPanel,
  and the web panels EnvPanel, TestsPanel, TracesPanel, DependenciesPanel (`src/editor/RoutesPanel`
  is the left-dock Routes tab, with a filter field).
- `src/devserver/DevServer` runs the bundled `tools/devserver/devserver.mjs` or the project's Vite.
  `tools/package.json` pins typescript 5.9.3, typescript-language-server 5.3.0, svelte-language-server
  0.18.5 and typescript-svelte-plugin 0.3.52 (`npm ci` during the build); `tools/fetch-js-debug.cmake`
  downloads js-debug 1.140.0 (SHA-256 checked) into `tools/js-debug/`; `tools/otel/collector.mjs` is the
  loopback OTLP/HTTP JSON collector. `data/language-specs/svelte.lang` is copied to the cache like the
  style scheme.
- `data/boilerplate/` the Boilerplate menu's snippets (installed to `share/kev-cpp/boilerplate`, not a
  GResource, so a file dropped in shows up; `_README.md` is the format).
- `data/` icons (GResource-embedded), `packages.json` catalog, `.desktop` template. `data/art/` holds the
  icon sprite sheet, the classic Dev-C++ toolbar sheet (`classic-toolbar-sheet.png` → `kevc-classic-*`,
  used by the toolbar where Dev-C++ had the button), the C++/C/TypeScript logos (`logos/`, New Project dialog) and `make_icons.py`, which generates `data/icons/hicolor/*/actions/kevc-*.png` and
  `data/kevcpp-ui-icons.gresource.xml` (committed; see docs/ICONS.md). Only the app icon is installed
  into the system icon theme. `data/kevc-theme.css` + `data/styles/kevc-slate.xml` are the Slate colours.

## Decisions worth keeping

- **Build files**: the IDE owns only the `# >>> Kev-C++ managed` … `# <<< Kev-C++ managed` block and
  regenerates it from the `.kevc`; user text outside it is preserved byte-for-byte (tested). Sources
  are listed explicitly (no GLOB). `SourceWatcher` resyncs on file create/delete/rename (250 ms debounce).
- **Opening a folder** (`openFolder`, also `kev PATH` from a terminal): a `.kevc` opens that project;
  else CMakeLists.txt asks to adopt it; else a `package.json` makes it a TypeScript project kept in
  memory only (`ProjectSession::openWebFolder`, no `.kevc` written); else a plain folder. `data/kev`
  is a shell script installed next to kev-cpp; it runs the IDE under `setsid -f` so the terminal is freed.
  The Terminal tab starts its shell the first time it's shown. It puts the folder an installed kev-cpp
  runs from (one with `kev` beside it) first on its shell's PATH: Debian-based desktops don't read
  `~/.profile`, so `~/.local/bin` is often missing.
  It sets KEVC_TERMINAL_PATH_ADDED to that folder. Both installers' `link_kev` ignore that entry
  when checking PATH (updates run in the Run tab), and offer a `/usr/local/bin/kev` symlink.
  `KEVC_LINK_DIR` redirects the link for tests.
- **IntelliSense** = clangd (`--query-driver=gcc,g++` so gcc's headers are used) + typescript-language-server.
  Completion follows GtkSourceView's model: populate returns SortListModel(FilterListModel(store)),
  refilter only updates the filter. When the server says `isIncomplete`, refilter re-requests.
  Ranking: typed-prefix first, then shortest match, then the server's sortText (otherwise clangd
  buries e.g. `std::cout` in files without `#include <iostream>`). clangd restarts once
  compile_commands.json appears. LSP hover is suppressed while the debugger is paused.
- **Closing the completion list and the hover** (`EditorTab::closePopups`): GtkSourceView 5.12's popups
  are non-grabbing popovers (autohide off, so typing stays in the view), and it closes them only on
  keys, cursor moves out of the word, scrolling and unmap. They stayed over the window, and over other
  programs' windows, after a click elsewhere. `gtk_source_completion_hide()` only hides: an answer the
  server sends later is shown whatever has the focus (`complete_cb` never checks), so closePopups
  cancels with `block_interactive()` + `unblock_interactive()`. Triggers: the view's focus leaving
  (into its own popups, the hover's lightbulb or the context menu, isn't leaving), a press on the
  window's surface in the view (presses on a popup's widgets pass through the view too), the window
  going inactive (a hover with focus elsewhere), Escape with nothing showing (a request still on its
  way; that watch is on the tab, since the list's own key controller on the view runs first and hides
  before passing Escape on), and a press on a popup's surface outside its box: the surface is 20 px
  larger than the box and GTK gave it presses meant for the line being typed. Popups are found by
  type name (`GtkSourceAssistant`, private) among the view's children, watched with
  `gtk_widget_observe_children`. GUI tests: a stand-in `clangd` on PATH that holds completion answers
  back 1.5 s reproduces the late answer; GtkSourceView's first click on a proposal selects it, the
  second inserts it (an XTest warp-and-click lands on the text instead).
- **Debugger** = gdb `--interpreter=mi3` with `mi-async on`, `-enable-pretty-printing`, debuginfod
  off, program I/O on a VTE pty (`-inferior-tty-set`). C++ struct children come under
  `public/private/protected` pseudo-children: flattened. Pointers (not char*/void*) show their
  pointee via `-var-info-path-expression` + `-data-evaluate-expression *(…)`. Expanded rows are
  remembered by path across steps (`ExpandedRows`). Keys: F5 debug, F6 over, F7 into, Shift+F7 out,
  F8 continue, Shift+F5 stop; click a line number for a breakpoint.
- **Breakpoint kinds** (core/Breakpoints; the user wants them for C/C++, JavaScript and later STM32):
  standard, IF (stops when a condition holds), live (never stops; each time the line runs its values
  show after the line and in the Breakpoints tab, `i = 41, total = 1523.5   ×42`), and break when a
  value changes (a watch on an expression, not on a line). Right-clicking a line number shows them
  (EditorTab's gutter popover, caught in the capture phase or the text menu opens instead); so do the
  Debug menu, the text's right-click menu and the Breakpoints tab's buttons. Marks use one category
  per kind with the Breakpoint on the mark (`kevc-breakpoint` data). Saved per project: standard ones
  as plain line numbers as before, the others as objects; value watches as `valueWatches`.
  - gdb: IF = `-break-insert -c`. Live = `-dprintf-insert` whose arguments go through Python
    functions defined at start (`gdbLivePython`, sent hex-encoded): a dprintf whose expression fails
    halts the program silently, the functions turn errors into `<message>` text. No expressions =
    `$_kevc_locals()`. dprintf output arrives as console records starting `<<kevc-live:ID>>`; they
    never reach the GDB Console. A gdb without Python (some arm-none-eabi-gdb) gets breakpoints that
    stop, read, and `-exec-continue` without reporting a stop. Breakpoints are placed only after
    gdb answers the Python command. Value watches = `-break-watch`; one that can't be placed yet (a
    local not in scope) is retried at every pause and after `watchpoint-scope`.
  - gdb's `=breakpoint-modified` records carry `script={"…"}`, a brace list of bare strings; the MI
    parser reads it as a list (it used to fail and the raw line counted as a live hit).
  - js-debug: IF = `condition`, live = `logMessage` (`<<kevc-live:ID>>{a}<<kevc>>{b}`), caught in
    output events. A live breakpoint naming nothing stays a plain breakpoint: JsDebugger reads the
    innermost scope with variables (not Global) and continues. js-debug has no data breakpoints, so a
    watched property (`player.score`, `items[0]`; plain variables can't be) becomes a getter/setter
    whose setter runs `debugger;` (`jsWatchInstall`, evaluated when paused); after each stop
    `jsWatchLastChange()` says whether it was one, and the first frame with a file is shown.
  - Live updates are drawn at most every 150 ms (`flushLiveValues`). Editor value labels are text
    view overlays that are hidden and reused, never removed: GTK 4.14's gtk_text_view_remove()
    refuses overlay children.
  - Test hooks: `KEVC_GDB_NO_PYTHON=1` takes the no-Python path; `KEVC_GDB_LOG=<file>` logs gdb's MI
    traffic both ways.
- **Dev server**: loopback only, `..` rejected with 403, bare npm imports rewritten to an explanatory
  module, exits code 2 if the port is taken, and exits when its stdin pipe closes (IDE crash).
- **Keys GTK steals**: F10 opens the menubar and Alt+letter triggers mnemonics, so MainWindow claims
  F10 and Alt+P in a capture-phase key controller.
- **Toolbar** (`MainWindow.ui`): plain buttons name their `win.*` action, so they grey out with it.
  The Start/Stop ones (Compile, Run, Compile & Run, Rebuild, Clean, Debug, Continue, and the web
  build group's Run in Browser, Check Types, Production Build) aren't bound: a `TaskButton` over each
  starts the task or stops it, and `updateToolbar()` owns their enabled state (Stop must work while
  the action is off). A `Task` records which button started the running build (`buildTask_`) or
  program (`programTask_`); that button shows Stop until it ends. The "build" group is two boxes in
  the design, `buildGroup_` (the compiler's) and `webBuildGroup_` (kevc-web-* icons; its buttons run
  the same `win.run`, `win.compile`, `win.rebuild`); applyProfile shows the one the project uses.
  The Debug button wears `kevc-debug` (the green bug) in web projects (`TaskButton::setIcon`).
  Icons are 24 px through the theme (`.kevc-toolbar button.image-button`). Call `updateToolbar()` after anything that
  starts or ends a build, program, debug session (or changes its state) or the dev server.
- **Slate theme** (colours of Embarcadero Dev-C++ 6's dark style): `Application` switches the app to
  GTK's built-in "Default" dark theme whatever the desktop uses and layers `kevc-theme.css` on top,
  so it looks the same everywhere. The editor scheme is copied to `~/.cache/kev-cpp/styles/` at
  startup because GtkSourceView 5.12 can't read schemes from a GResource. The toolbar is a lighter
  slate than the rest so the icons' black outlines show.
- **Docking**: panel tabs are dragged with DockManager's own `Gtk::DragSource` (the content is the
  panel widget as a GTK_TYPE_WIDGET value), not GtkNotebook's detachable tabs. GTK 4.14's notebook
  drag offers the tab to other programs; if one reads it mid-drag (Cinnamon's desktop does) and the
  tab is then dropped on another notebook, GTK dereferences a cleared `detached_tab` and crashes.
  Drop targets: every dock notebook (insert before the tab under the pointer), the main window
  (`acceptFloatingDrops` → own window), and a cancelled drag (dropped outside) → own window.
- **Old GPUs**: GTK 4 needs OpenGL 3.3/GLES 3.0; without it GTK 4.16+ uses Vulkan on lavapipe (CPU),
  and XLibre 25 + Mesa crocus (Intel Ironlake, e.g. Panasonic CF-19) segfaults copying its frames
  into windows not a multiple of 128 px wide (the New Project dialog). `Application` probes
  `prepare_gl()` at startup and sets `GSK_RENDERER=cairo` if it fails (unless the user set one).
- **Web flavours** (`WebProject::detect`, never saved): `@sveltejs/kit` → SvelteKit, `svelte`+`vite` →
  Svelte, `vite` → Vite, else Plain (bundled server on 5465). Vite runs directly as `node vite.js dev`
  (one process, dies with the IDE) on the first free port from 5173 with `--strictPort --host 127.0.0.1`.
  `.bin` tools are resolved to their scripts and run with our node (`nodeBin`), not via PATH: npm's
  `.bin` entries are symlinks, pnpm's are `#!/bin/sh` shims whose `exec node "$basedir/…"` line names the script.
  `refreshWebProject()` ends with `updateServerPage()`: the Dev Server panel's stopped text names the
  project's server, and setProject used to set it before `web_` was read (a SvelteKit project said it
  served the folder on 5465).
- **Toolbar groups / panels**: named groups (file, edit, build, debug, project, web) and closable
  panels, Auto/Shown/Hidden per profile in settings (`/toolbars/<id>/<profile>`, `/panels/<id>/<profile>`);
  `applyProfile()` after every open. Defaults live in `ProjectKinds.cpp` (web-only: web toolbar,
  dev-server/tests panels; env, traces and deps start closed, so a web project has seven tabs, and
  open from Tools → Environment Variables / Request Traces, Project → Outdated and Vulnerable
  Packages or View → Panels). On top of that, what can't apply is gone, not just off
  by default, and one table decides it (the user's rule: working on one kind of project, never see
  another kind's things): `projectTools(profile, web_)` gives a `ProjectTools` (compiler, gdb,
  debugger, webBuild, devServer, packageJson, svelteKit) that `toolbarGroupApplies`, `panelApplies`,
  applyProfile and updateMenus ask. C/C++ hide the web group, web panels, npm menu items and
  dev-server Tools items; web hides the project group, Debug/Release, Clean, Packages/Project Options
  and the Debug panel's GDB Console (`DebugPanel::setGdbConsoleShown`); plain TypeScript has no
  debugger (js-debug launches Vite), so its debug group, Debug panel, Watches tab and the whole Debug
  menu go (updateMenus takes `debugMenu_` out of `menubar_` and puts it back after Execute); the npm
  buttons, menu items and the Tests/Dependencies panels wait for a package.json; env/traces need
  SvelteKit. Nothing or a plain folder open uses none of the tools: the file and edit groups and the
  Terminal show, the Project menu waits for a folder, Execute for something to build, Debug for a
  debugger (updateMenus takes each out of `menubar_` and puts it back before the next one present).
  In web projects the compiler and compile-log panels are titled Problems and Output
  (`DockManager::setTitle`, `win.panel-problems`/`-output` in View → Panels, `logName()` in
  messages). `recheckWebProject()` (before
  a build, the dev server, Install, JS debugging and Toolchain Info) re-applies the profile when
  package.json changed what the project uses. `ProjectKindsTest` holds the whole table, one letter
  per case. Such items are also left out of View → Toolbars/Panels. `updateMenus()` runs on every applyProfile: the design's Project,
  Execute and Tools menus have a section with an id for each case (web names: Check Types,
  Production Build) and it picks the ones that apply; View → Toolbars/Panels and File → Close
  Project/Close Folder list every item with `hidden-when="action-disabled"`, and it (or
  updateToolbar) disables the actions that don't apply. Install Dependencies' label is the design's
  with "npm" replaced by the project's package manager.
- **Dock tabs and the bottom dock's height** (DockManager, decisions in core/DockLayout): when a
  dock's tabs don't fit, names go from the right and icons stay (the selected tab keeps its name
  first; the name becomes the tooltip), so the row never gets GtkNotebook's scroll arrows. Widths are
  estimated, not measured, since a hidden name has no width to ask: `tabChrome_`/`tabGap_`/
  `tabInset_` start at the Default theme's 24/8/8 and are re-read from the widgets only while every
  tab is in view (a scrolling row puts the first tab after an arrow). `notebook.kevc-dock tab` has
  `min-width: 0`, or GTK's 30 px minimum makes bare tabs wider than estimated. The bottom dock is
  fitted in the same frame as a resize: `columnWidth_`, an untargetable GtkDrawingArea in
  `editorArea_`, reports the column's width through its `resize` signal, and GTK loops the layout
  phase before painting. The ⋮ button is on the selected tab only; a right-click on any tab selects
  it and opens its menu from idle. A reopened panel goes back to its registered place
  (`dock::reopenPosition`). Height: 30% of the column, 200 px at least (`dock::bottomHeight`), until
  the user drags the divider; a drag is a `position` change while a pointer button is down (a legacy
  controller on the window in the capture phase, made with the C API: gtkmm 4.10 has no wrapper, and
  DockManager keeps its own reference since the window drops its controllers first). The chosen
  height is `bottomHeight` in layout.json.
- **Closing the bottom dock down to its tabs** (the user's request: an X at the right of its tab row,
  then a ^ chevron to open it): `bottomDockToggle_` is the design's `action-end` child of `bottomDock_`,
  bound to `win.toggle-bottom-dock` (View → Bottom Panel, ticked while open); DockManager swaps its
  icon (`window-close-symbolic` / `kevc-chevron-up-symbolic`, a filled-path SVG in kevcpp.gresource.xml,
  since Adwaita's pan-up is a triangle). Collapsed = GtkNotebook's own page GtkStack hidden (found by
  type: the notebook's child in GTK 4.14), the design's height-request dropped, and the handle set to
  `max-position` (re-pinned on every max-position change). A position beyond max isn't clamped: GTK
  4.14 then lays the dock out below the window's edge. `vpaned_` has `shrink-end-child` false so the
  dock keeps at least its tab row. Opens again on: the chevron, a primary click on any tab (a capture
  GestureClick on the notebook; not the ⋮ or the chevron), dragging the handle above max-position (the
  drag goes on as the new height), `show()` (builds, runs, debugging). Right-clicks and tab drops only
  `select()`. `bottomCollapsed` in layout.json; Reset Panel Layout opens it. Closing with the focus
  in the dock moves it to the editor (after any menu choice GTK keeps the focus on the menu bar).
- **Custom buttons** (the user's request: up to five text buttons with a border on the toolbar's top
  row, each running a command like `python3 ./tools/x.py` or `~/kevin/app.sh`, saved in the .kevc so
  they travel): `Project::customButtons`, a top-level `customButtons` key rather than part of "ui",
  because an older Kev-C++ keeps unknown top-level keys (`extra`) but drops unknown "ui" ones. A web
  folder without a .kevc keeps them in ProjectState, like its ProjectUi; plain folders have none (the
  item is greyed out without a project). The design holds five buttons (`customButton1_`…`5_`, class
  `kevc-custom-button`, outlined in the theme CSS) in `customGroup_` at the end of the top row, an
  entry in toolbarGroups_ that applyProfile skips (shown when a button is on the toolbar), plus
  `toolsCustomSection_` (one item per button, `win.custom-button(i)`; labels double '_') and
  `customButtonMenu_` (their right-click menu). Commands run as `/bin/sh -c` in the project root (the
  same on any computer). Output tab ticked (default, `showOutput`; .kevc files from before say
  `inRunTab`): each button runs in a TerminalPane of its own (`customOutputs_`), a bottom-dock panel
  titled with the button's text, made on first use and kept for the session (`DockManager::add` with
  `remembered` false: not in View → Panels, place not saved, skipped by applyProfile's loop and the
  per-profile shown/hidden settings). It used to be the Run tab, which holds one program, so a tool like
  the user's tilemap editor blocked F9/F5 (the user's request: tool and program at once). Which tab a
  click uses is `custom::click` (stop the one running that command; else its last tab; else a closed
  project's; else a new one below five; else the first ended one). The button is `kevc-running`
  (accent) while its command runs. closeProject stops them and closes their tabs. Unticked:
  g_spawn_async with setsid() as child setup, so it outlives Kev-C++ and isn't stopped with the IDE's
  children; a non-zero exit is reported in the status bar (127 = command not found).
- **Status bar** (`statusBar_`): `status_`, then `cursorLabel_` (Ln/Col and the selection's length
  from `EditorTab::signalCursorMoved`, hidden when the current page isn't an editor) and
  `projectChip_` (`updateTitle()`, which applyProfile and the Debug/Release list call: name, kind,
  then the configuration or a web project's package manager; hidden with nothing open). View → Project/Right Panel are
  boolean actions that follow each dock's `visible` (`dockToggles_`), greyed for an empty dock; Bottom
  Panel follows whether the bottom dock is open, not closed down to its tabs.
- **Boilerplate for the open project**: a top-level folder's `_folder.txt` may say `projects: cpp c`
  (or `web`, `svelte`); `boilerplate::forProject` moves the other kinds' folders into Other
  Languages. MainWindow keeps the scanned tree (`boilerplateScanned_`) and `arrangeBoilerplate()`
  runs on every applyProfile. `BuiltInLanguageFoldersNameTheirProjects` fails for a new built-in
  language folder without the line.
- **Welcome tab's keys** are `welcomeKeys(ProjectTools)` in two labels side by side (aligned in any
  font): F9 is "check types" in a web project, and nothing open lists no build or debug keys.
- **New Project's list** has "C and C++" and "Web" headings (the list box's header function; each
  template names its group) and scrolls inside a height taken from the monitor, so Create stays on a
  768 px screen.
- **JS debugging**: js-debug's `dapDebugServer.js` on a free port; the root `pwa-node` session launches
  Vite; js-debug's `startDebugging` reverse requests each get a new TCP session; once Vite prints its
  URL a `pwa-chrome` session opens it if a Chromium-based browser is found (`/web/chrome`), else the
  normal browser opens it (server code only). Debug actions dispatch to `jsDebugger_` or gdb.
  `.svelte` breakpoints go to browser sessions only (`dap::sessionWantsBreakpoints`): in Vite's SSR
  build of a component the source map doesn't lead back, so it paused on lines that don't exist.
  GUI tests: Playwright's Chromium (`~/.cache/ms-playwright/chromium-*/chrome-linux64/chrome`) as
  `/web/chrome`; it opens on the Xephyr display, and keys go to whichever window is under the pointer.
- **Test hooks in settings**: `/web/browser` (tests point it at a script that records URLs) and
  `/web/chrome`; never let tests open the user's real browser.
- **Versions and releases**: a build's version is its commit, `YYYY.MM.DD.HHMM-<hash>` in UTC
  (`cmake/version.cmake` writes `build/generated/kevc_version.h` on every build; only
  `src/app/BuildInfo.cpp` includes it, `+changes` marks a dirty tree). Pushes to master run
  `.github/workflows/release.yml`: build + tests on ubuntu-24.04, `packaging/make-release.sh` (install
  tree + `packaging/install-release.sh` as `install.sh`), `gh release create v<version>`. Help → Check
  for Updates: curl GitHub's releases/latest, `core/Version` compares by commit time, the download and
  `install.sh --prefix <prefix of the running binary>` run in the Run tab (sudo prompts work there).
  `KEVC_PRETEND_VERSION=2026.01.01.0000-0000000` makes a build look old, to test updating.
- **GTK designer**: the `.ui` file is the only model. `UiDocument` keeps each node's source text and
  rewrites only edited nodes (new ones are indented like their neighbours); uids are unique in the
  process, and undo reparses a text snapshot, finding the selection again by its child-index path. The
  preview is GtkBuilder building `makePreview()`'s copy in-process: windows become boxes, templates
  objects, unknown classes labelled placeholders; signals, closures and event controllers are dropped.
  Its frame can't be targeted or focused, so a click layer above it picks widgets
  (`gtk_widget_pick` with NON_TARGETABLE). Mnemonics are stripped (Alt+key would otherwise fire them in
  the IDE window) and empty action groups shadow `win.*`/`app.*` for action-name buttons. Theme CSS
  under `.kevc-design-frame` restores GTK's Default look where the Slate rules would restyle the design.
  Drags carry "new:<class>" or "move:<uid>"; the page remembers which (`dragging_`) since a drop
  target only sees the data on drop. Notebooks and stacks in the preview show the page holding the
  selection (a click on a tab selects its label, which turns to its page) and keep their pages
  across the rebuild that follows every edit (`revealSelection`, `notebookPages_`). A top-level
  container (a panel) previews at 640×420, not its natural size. A search bar previews open.
  Rebuilding the property list destroys the focused field, whose focus-out would commit stale text:
  every commit returns while `syncing_` is set. Menus (DesignerMenus.cpp, core/UiEdit's menu
  functions): the outline lists top-level `<menu>`s with their submenus, sections and items; a part's
  properties are its id and its `<attribute>`s (label, action, target, accel, icon, hidden-when);
  entries are added (Add Item/Section/Submenu, into the selection or after a selected item), moved,
  copied, pasted and deleted; ids are unique across objects and menus; selecting a part outlines the
  widget whose property names its menu. The palette's "Menu" adds a top-level menu.
- **Designer code**: generated files (`x.ui.h/.cpp` gtkmm, `x-ui.h/.c` C) are rewritten on every save
  once they exist (that's the opt-in); the user's files are only created when missing. gtkmm windows
  come from `Gtk::Builder::get_widget_derived`, and signals connect with `g_signal_connect_data`
  (swapped) to a lambda calling the virtual handler, so any signal works without a gtkmm signal
  table. C stand-ins are `__attribute__((weak))`. TypeInfo (`designer::gtkTypes()`) asks GType for
  signal signatures and property kinds, and checks gtkmm's headers via pkg-config; the project templates use
  `ui::basicGtkTypes()`. `MainWindow::addSystemPackage` adds gtkmm-4.0/gtk4 when code is written,
  in projects whose CMakeLists.txt Kev-C++ manages; in one that keeps its own, it says (a dialog the
  first time) which generated .cpp files no CMakeLists.txt names yet (`cmake_gen::unlistedSources`).
  The generated `create(args…)` passes extra arguments on to the derived class's constructor.
  Code is generated for top-level windows and for top-level GTK widgets no other object names (a
  panel). A widget's `create()` returns a `Glib::RefPtr<T>` that holds a reference: GtkBuilder's is
  the only one, so it would die with the builder, and deleting a gtkmm wrapper of a builder-made
  widget doesn't release it; dropping the last reference does, and gtkmm then deletes the wrapper.
  In C a widget comes back with a new widget's floating reference (`g_object_force_floating`).
  A root's class also gets the top-level objects and menus beside the roots that it names, directly
  or through one it names (a menu bar's menu-model, a menu button's popover, a text view's buffer),
  and those nothing names; their handlers connect too. Menus, submenus and sections with an id are
  `Glib::RefPtr<Gio::Menu>` members (`GMenu *` in C).
- **Kev-C++'s own windows (G4)**: each gets a `.ui` beside its class (`src/ui/SplashWindow.ui`),
  handled exactly like a user's gtkmm design: the designer writes `SplashWindow.ui.h/.ui.cpp` on save
  (base class `SplashWindowUi`, global namespace; ids end in `_` so members follow our convention),
  the class derives from it and adds behaviour, `create(…)` builds it. Generated files are committed
  and listed in CMakeLists.txt by hand; `UiCodegen.KevCppsOwnDesignsMatchTheirCode` fails when a .ui
  changed outside the designer. Done: the splash, every dialog (step 2: About, Toolchain,
  MessageDialog, New Project, Project Options, npm Packages), the panels (step 3: Compiler,
  Classes, Search, Routes, Environment, Tests, Traces, Dependencies, Debug, Watches, Dev Server,
  Welcome; MainWindow holds them as `Glib::RefPtr`s) and the main window (step 4: `MainWindow.ui`
  with every menu, plus ProjectTree, CompileLog and TerminalPane). Next: step 5, the designer gaps
  (docs/ROADMAP.md). Not designs: DesignerPage, EditorTab, QuickSearch (in `quickSearchSlot_`),
  DockManager's floating windows. A designed widget is held only by its parent: never take
  one out of its container to re-add it later (show/hide it, as the Routes page is). Signals whose
  handlers need arguments (`row-activated`) stay connected in code; a widget made in C++ goes into
  an empty Box in the design (the left dock's pages hold the panels that way), and a button made in
  C++ for its behaviour becomes behaviour over a designed button (TaskButton). A GtkTextTag must
  be a `<child type="tag">` of its table; a VteTerminal is fine in a design once its type is ensured. A list's empty message is its `<child type="placeholder">`. Lists, rows
  and drop-down choices that come from data stay in code, under headings and frames from the
  design; the design shows every optional part (a prompt's entry, an error line) and the class
  hides what a case doesn't use.
- **Message boxes** are `MessageDialog.ui`, not Gtk::AlertDialog (whose window a design can't
  describe). Escape or the close button choose the cancel button, as AlertDialog did; askChoice's
  callback runs from idle, after the box is gone. The focus goes to the default button before the
  window maps: otherwise GTK focuses the selectable detail, which then shows all its text selected.
  The detail scrolls only when it's taller than the box allows; a scrolled window that may scroll
  asks a wrapped label for its height at too narrow a width, leaving a gap. `.kevc-plain` gives a
  scrolled window that's part of a layout the window's background instead of a list's.
- **Editor tabs' right-click menu** (the design's `tabMenu_`, a PopoverMenu parented to editorArea_):
  a capture-phase GestureClick on `editors_` finds the tab under the pointer (the label's parent is
  GtkNotebook's tab, padding included; tabs scrolled away are unmapped) and makes it current before
  the menu opens, as Visual Studio does, so its actions (`close-tab`, `close-other-tabs`,
  `close-tabs-right/left`, `close-all-tabs`, Ctrl+Shift+W as in Dev-C++) just act on the current tab
  and work the same from File → Close All. Presses elsewhere aren't claimed and reach the editor.
  `closeEditors` asks one question for the pages' unsaved changes (closeAllEditors uses it too).
  `updateTabActions()` greys out choices that would close nothing; it runs on switch-page and
  page-reordered and from addDocumentPage/removeEditor, not on page-removed (should GtkNotebook emit
  it as the window is destroyed, MainWindow's members would already be gone).
- **Project tab file operations**: ProjectTree only emits rename/delete/new/move signals (context
  menu, F2/Delete, drag and drop); MainWindow does them with `core/FileOps` checks, so open documents
  follow (`DocumentPage::moveTo`; editors are detached from and re-attached to the language servers)
  and breakpoints move with them. Delete uses the trash (`g_file_trash`), with a permanent-delete
  fallback. Drags carry the row's GFileInfo, which no other program can read, so rows never leave
  the tree. GUI tests set `XDG_DATA_HOME` so test deletions don't land in the user's real trash.
- **Open Containing Folder / Open This Folder / Open Terminal Here** (the Project tab's menu; the
  design hides the items whose action is off, so a file shows the first, a folder or the empty space
  the other two): `process/FileManager` asks `org.freedesktop.FileManager1` (ShowItems selects the
  file, ShowFolders) over D-Bus, else opens the folder with the desktop's folder handler. Open
  Terminal Here uses the Terminal tab: at the shell's prompt (the pty's foreground group is the
  shell, `TerminalPane::busyWith`) it types Ctrl+E Ctrl+U and `fileops::cdCommand` (`cd ./src`, so
  CDPATH can't redirect it); with a program running it asks, then restarts the shell there. GUI
  tests: a private bus from plain `dbus-run-session` still auto-starts Nemo (its FileManager1
  activation file) on the shell's DISPLAY, the user's screen. Use `--config-file` with a bus config
  that has no service dirs, run with DISPLAY=:5, and put a logging FileManager1 on that bus.
- **The Project tab's folders are `FolderListing`s (ProjectTree.cpp), not GtkDirectoryList**: that one
  handles its monitor's events in order and waits forever for a file it can't read, so once a file is
  created and gone before it looks (every save: `g_file_set_contents` writes `name.XXXXXX` and renames
  it over the file), the folder never updates again (GTK 4.14.5; GTK's main branch still did in
  2026-11). FolderListing reads the folder on a high-priority idle (GtkTreeListModel makes and drops a
  folder's model just to ask whether it can expand) and skips files already gone. A file saved over
  keeps its row (a new one would close an open folder).
- **Running Servers** (`win.running-servers`; Tools menu and `serversButton_` on the web toolbar, both
  SvelteKit only, as the user asked): the user's listening TCP sockets (uid from /proc/net/tcp), their
  processes found through /proc/<pid>/fd socket links. Each is probed with `GET /@vite/client` (Vite
  answers it without running the app's routes; other servers 404 it), all at once on a BackgroundJob,
  3 s each, cancellable in 100 ms slices. Silence from a node/python/… process is "No: stuck?", from
  anything else "No answer" (it may not speak HTTP); state 'T' is "suspended". Kill re-checks the PID
  still holds the socket, sends SIGTERM + SIGCONT, SIGKILL after 3 s, on a timer the window doesn't
  own. A killed row stays in place ("Stopped") until Refresh: rows closing up under the pointer put
  the next program's Kill button there.
- **Boilerplate menu** (`boilerplateMenu_` in MainWindow.ui, after Search): folders are submenus, files
  are items (`win.boilerplate`, target = the path relative to its root). Two roots, merged by on-disk
  name: the built-in one (`$KEVC_BOILERPLATE_DIR`, `share/kev-cpp/boilerplate` beside the binary, else
  `data/boilerplate` in the source tree) and `$XDG_CONFIG_HOME/kev-cpp/boilerplate`, whose files replace
  built-in ones at the same path. A file's extension is its language (`boilerplate::fits`: a .cpp snippet
  goes into C++ files and headers, .css into CSS/Svelte/HTML, .txt anywhere); a misfit goes into a new
  file, and with nothing open the text goes to the clipboard. The design holds only the last section
  (Save Selection, Open My Boilerplate Folder); `refreshBoilerplate` rebuilds the rest only when
  `signature()` changes. At startup `loadBoilerplate` scans on a BackgroundJob instead, and every
  (re)build goes into the menus a few entries per idle slice (`fillBoilerplateSlices`; see Startup
  speed). It watches every folder of both trees with GFileMonitors (for the user's tree before it
  exists, only that name in `~/.config/kev-cpp`, or each settings save rescanned), not window
  activation: opening a nested submenu deactivates the window on X11, and a rebuild while a menu is open
  closes it, so a rebuild waits while any popover under `menuBar_` is visible. GTK 4.14's menu bar
  often opens the menu left of Boilerplate (Search, Edit) when an item three menus deep is chosen (two
  deep never does): `afterMenuChoice` closes any menu-bar popover that shows in the 250 ms after a
  choice, then inserts. The editors' right-click menus have the same tree under Insert Boilerplate
  (`editorBoilerplateMenu_`, `cppEditorBoilerplateMenu_`, filled with it). Those right-click menus
  are sliding GtkPopoverMenus, which name each submenu's page after its raw label and open the first
  page of a name (the menu bar's nested ones don't): two folders called Components (CSS's, Svelte's)
  opened the same page. `distinctSubmenuLabel` gives repeats (and "main", the top page) zero-width
  spaces. Placeholders are
  `{{name}}` (not `${}`, which TypeScript, CMake and shell use); unknown names stay as written. Inserted
  text is indented like its line, replacing the line's leading whitespace (`Insertion::fromLineStart`);
  whole lines selected for `{{selection}}` keep their indentation as the base. `includes:` headers the
  file lacks go after its last #include in the same undo step (`missingIncludes`). `sfml: 2|3` items
  show only when that SFML is installed (`sfml::detect().major()`, 3 with none; `forSfml`); SFML 2's
  are in "C and C++/SFML 2". `packages:` modules go through `addSystemPackage`, sfml-* ones through
  `linkSfml` (pkg-config, SFML's CMake package or a download). This replaced an Edit → Insert
  Boilerplate with SFML/GTK snippets compiled into the program (3e71025): its SFML 2 snippets, missing
  #includes, `linkSfml` and right-click submenus were kept. `Boilerplate.BuiltInBoilerplateIsWellFormed`
  checks every built-in file (a description, only placeholders that get filled, every `ask:` used,
  sfml-* packages with an `sfml:` line); `BuiltInWholeFilesCompile` compiles every whole C/C++ file
  with what's installed (skipping what isn't, and sources that include their partner header).
- **Editor font** (View → Preferences, `PreferencesDialog.ui`; View → Larger/Smaller/Default Text Size,
  Ctrl+Plus or Ctrl+=, Ctrl+Minus, Ctrl+0): one setting, /editor/font (family, size in points, weight,
  style), for every project. `Application` owns a CSS provider holding only the `.kevc-editor` rule
  and reloads it on every change, so every editor, the designer's XML view and the dialog's preview
  (a label with that class) restyle at once; the gutter's line numbers inherit it. The dialog
  applies each change as it's made (no OK/Cancel). Its font and style lists come from Pango: fixed-width
  families unless the box is unticked (the current family is always listed, a missing one as
  "(not installed)"), a family's own faces before synthesized ones; changing family keeps the nearest
  style (`closestFace`). The preview scrolls inside a fixed height, or large sizes would widen the
  dialog past the screen.
- **Toggle Comment** (Ctrl+/, `win.toggle-comment`; also Ctrl+KP_Divide): core/Comments decides,
  EditorTab::toggleComment applies through applyEdits (one undo step) and selects several lines with
  their markers so pressing it again undoes it. Styles come from GtkSourceView's language metadata
  (`line-comment-start`, `block-comment-start/end`), with HTML/Svelte `<script>`/`<style>` sections
  found by scanning the text. GtkTextView binds Ctrl+/ to Select All; the application accelerator runs
  first. A block's `/*` line goes in at the end of the line above, so breakpoint marks stay put.
- **Search is visible without knowing it's there** (the user's rule: a first-time user must find it at
  a glance, no instructions): `QuickSearch` sits in the middle of the menu bar's row (a CenterBox
  around the PopoverMenuBar, like Visual Studio's and VS Code's) and drops down file-name matches
  (fuzzy, scattered mid-word letters rejected) plus the first 8 text matches, with a last row to the
  Search tab. Ctrl+P focuses it. Ctrl+Shift+F is the left dock's Search tab, second after Project (all
  matches as you type, grouped by file, stops at 2,000; open editors searched with their unsaved
  text). The Project tab's own field lists file names in place of the tree; the Routes tab filters.
  The bottom dock's old "Find Results" placeholder is gone: build output there would bury results.
  All of them list files with `search::listFiles` (the Project tab's hiding rules) on a BackgroundJob.
  The left dock's tabs keep their names where they fit (selected, then Project, then Search:
  `fitLeftTabs`, measured on every switch and pane resize). EditorTab's scrollToCursor scrolls back
  to column 0 when the cursor and selection fit, so jumps don't hide indentation.
- **QuickSearch's drop-down** is a non-autohide popover (autohide would take the keyboard from the
  field), as GTK's suggestion entry does. It closes on Escape, a choice, another widget taking focus,
  or a press on the main window's own surface outside the field: presses in the popover also pass
  through the window's capture controllers, so the surface check matters. Row activation is deferred
  to idle because activating empties the list.
- **Per-project state**: breakpoints and watches (and, for web folders, which have no .kevc, the
  ProjectUi: toolbars/panels shown, Debug/Release) are saved to ProjectStateStore whenever they change
  and before a project closes, and restored when it opens. C/C++ projects keep their ProjectUi in the
  .kevc ("ui"). With a project open, View → Toolbars/Panels and the Debug/Release choice change the
  project's ProjectUi; with nothing open, the per-profile settings as before. GUI tests must set
  XDG_STATE_HOME (and XDG_DATA_HOME, for the trash) to scratch folders.
- **No project open**: updateToolbar() also enables/disables the win.* build, run, debug and project
  actions, so menus grey out and their keys do nothing.
- **Toolchain Info** lists the open project's tools first ("This project uses", `toolchainToolUsed`)
  and the rest under "Not used by this project", so a web project doesn't open on gcc and gdb. A web
  project adds its own rows (`webToolchain`: package manager, Vite, svelte-check or the bundled
  TypeScript, the language servers, js-debug, the browser for debugging). Node packages show their
  package.json's version and are never run (`ToolInfo::runForVersion`); one that isn't installed says
  "Project → Install Dependencies". The list's scrollbar always shows (overlay scrolling off), since
  the grouped list is taller than the window allows.
- **C/C++ indenter**: a GtkSourceIndenter set on C/C++ buffers. GtkSourceView 5 asks is_trigger on key
  press, lets the input method insert the key, then calls indent() just after it (only if the IM
  inserted exactly that character). Triggers: Return, '{', '}', ':'. Decisions are in core/CppStyle
  (Allman braces, access specifiers at the class's indentation, ';' after a class body).
- **Auto Format** (Ctrl+I; Edit menu, editor right-click menu): the file, or the selected lines.
  C/C++ = clangd's textDocument/(range)formatting. A project's .clang-format applies: the nearest one
  up to the top of the project folder or of its git repository, never the home folder's or above
  (`format::clangFormatConfig`; the user's old ~/.clang-format gave every project LLVM's 2-space indents). Without one,
  clangd's --fallback-style only takes built-in names (none matches CppStyle), so clangd formats a
  stand-in copy opened under `$XDG_CACHE_HOME/kev-cpp/format/` beside a .clang-format holding
  `cppstyle::clangFormatStyle()` (ColumnLimit 120, not 0: without a limit clang-format 18 garbles a
  multi-line lambda that has more arguments after it, `x(); }, b);`, even in WebKit style). The
  stand-in's extension, `.kevc-format`, is one clangd can't compile (clang-format reads it as C++), so
  it's never parsed: a parsed copy's symbols stay in clangd's index after didClose and would show up
  in Find All References. It's also closed straight after the request (clangd formats the opened
  text). FormatTest runs clangd to check both. Web files: the project's prettier (`--stdin-filepath`,
  so its config and ignores apply; `--range-start/-end` for a selection) when it's installed, else
  typescript-language-server / svelte-language-server. Whatever comes back becomes the new text, and
  `format::diffEdits` turns old → new into small edits (whitespace between the same characters when
  that's all that changed, else a line diff) applied as one user action, so breakpoint marks stay on
  their statements. Nothing is applied if the buffer changed meanwhile.
- **The repository's own .clang-format** was fitted to the existing code (LLVM base, 4 spaces, 120
  columns, one-line ifs/loops/case labels/short in-class functions allowed). The older code was laid
  out by hand, so about 1,200 of its 33,000 lines still differ: format selections, not whole files,
  unless the whole repository is reformatted once. New files should come out unchanged by Ctrl+I.
- **Go to…**: LspManager::locations() for definition/declaration/typeDefinition/implementation/
  references; Go to Definition that lands only in .d.ts files asks typescript-language-server's
  `_typescript.goToSourceDefinition`. Several answers show in locationsPopover_ (parented to
  editorArea_). Right-click moves the cursor (outside a selection) so the menu acts on the clicked
  word; the items are the editors' extra_menu.
- **Possible fixes** (`win.show-fixes`, Ctrl+.; Edit menu, both editor right-click menus, and a
  lightbulb button in the hover over a diagnostic that has fixes): `LspManager::fixes` sends
  `textDocument/codeAction` (quickfix only) with the server's own diagnostic JSON (`LspDiagnostic::raw`:
  clangd matches by message, so the displayed message can drop its " (fix available)") and, for clangd
  files, adds an #include of every project header declaring the name the error says is unknown
  (`quickfix::unknownName`, `HeaderIndex` over the Project tab's files plus include folders outside the
  project, cached by size and time). clangd alone can't: its index only has headers some compiled file
  includes, so a new class's header is never suggested. A server fix that only adds
  one #include line becomes the same kind of fix (title `#include "X"`, placed by
  `boilerplate::missingIncludes` after the last #include), so both look and land alike; duplicates are
  dropped. Clients advertise codeActionLiteralSupport, or clangd answers with commands. The hover asks
  for its text and the fixes at once (`HoverParts`); the button re-requests the fixes on click
  (`MainWindow::showFixes`) rather than keeping edits that might be stale. Commands and edits to other
  files are left out.
- **Replace**: the find bar's Replace row uses GtkSourceSearchContext replace/replace_all; Find in
  Files' Replace All re-runs the matcher on each listed file (search::Matcher::replace, $1 groups for
  regex), writes files directly, and hands open modified editors their new text (one undo step).
- **npm Packages dialog**: package.json is edited as text (npm::setDependency/removeDependency), so
  formatting and key order stay; .npmrc keeps every line but registry ones. Newest versions and
  lookups for Add use `npm view … --json` with the dialog's registry flags, 4 at a time.
- **Packages found by find_package** (`Package::Source::CMake`: name, version, components, targets;
  options are set() before it). Made for SFML: SFML 3 built from source installs static libraries
  (`libsfml-graphics-s.a`) but its .pc files say `-lsfml-graphics`, so pkg-config modules compile with
  /usr/local's SFML 3 headers and link Ubuntu's SFML 2 (undefined references). `sfml::packagesFor`
  picks: SFML 3 with a CMake package → find_package (with `SFML_STATIC_LIBRARIES ON` when only the
  static targets are installed); an SFML only pkg-config knows (apt's 2.6) → pkg-config modules; none
  → FetchContent of SFML 3. `checkSfmlPackages()` (on open, after Project Options) offers the switch
  when a project's sfml-* modules name libraries that aren't in their -L folder
  (`missingPkgConfigLibs`), once per project in a session. Project Options lists such a package but
  has no way to add one by hand yet.
- **Copying build output**: the Compiler tab's rows are multi-select; right-click → Copy / Copy All
  and Ctrl+C put them on the clipboard as the compiler wrote them (`toText`: path:line:col: error:
  message). The Compile Log's own right-click menu copies a selection; the design's `extra-menu`
  adds Copy All.
- **Regenerating a design's code without the designer** (after editing a .ui by hand, or merging two
  edits of one): a short program that calls `gtk_init()`, then `ui::generateGtkmm(doc, name,
  designer::gtkTypes())`, linked with src/designer/DesignerTypes.cpp, build/kevcpp-resources.c and
  libkevc_core.a, reproduces the committed .ui.h/.ui.cpp byte for byte (it needs a display: run it on
  Xephyr's). With `ui::basicGtkTypes()` instead, non-widget objects come out wrong (CompileLog's
  `tags_` as a widget pointer).
- **Use Its Own CMakeLists.txt** (Project::buildFileManaged = false): no managed block, no source sync; the
  project's CMakeLists.txt builds as usual and runnableOutput() looks for `targetName` anywhere under
  the build folder. cmakeExecutables() lists add_executable() targets for the chooser. The repository
  has its own Kev-Cpp.kevc this way.
- **Splash** ("Kev-C++ Pro", the app icon, the version bottom right): Application::on_activate shows
  it once per start after presenting the main window, transient and modal so window managers centre
  it there (GTK 4 can't place windows). 640 px wide for the CF-19's crocus; closes after 2.2 s or on a
  click or key; `/startup/splash` false turns it off. GUI tests: it covers the window for ~2 s.
- **Startup speed** (the user's rule: light and fast, usable on old laptops like the CF-19): nothing slow
  runs before the window shows. Measured on a Ryzen 9 3950X, 2.3 s → 0.35 s to the window. The main
  window adds itself to the application first thing in its constructor: added after the Boilerplate
  menu's ~600 entries existed, GTK spent 1.5 s going over them again (2 ms the other way round). The
  menu bar makes a widget per entry as it's added (~0.3 ms each), so the Boilerplate menu fills in
  8 ms slices after the window shows, pausing while a menu is open. `Toolchain::detect()` only finds
  paths; Tools → Toolchain Info asks each tool's `--version` on a thread when it opens (gdb's alone took
  80 ms). PATH's node is asked its version only when a version manager's node could replace it and isn't
  it. The Terminal tab's shell (~/.bashrc, nvm) starts the first time the tab is shown. Cached copies of
  the style scheme and svelte.lang are rewritten only when they differ (each rewrite was two fsyncs).
  Still slow, not startup: an editor's first right-click takes ~0.9 s (GTK builds the menu, Insert
  Boilerplate's tree included, before parenting it to the text view). Measuring: perf is unavailable
  (perf_event_paranoid 4) and there's no valgrind; an LD_PRELOAD sampler (a timer signal on the main
  thread + backtrace(), symbolized with pyelftools) worked; poll for the mapped window with python-xlib.
- **git in the Project tab** is read-only, and the user wants no other git features (they use a
  terminal). Marks at the right end of each row (`git::Mark`): green check = committed and pushed,
  purple up arrow = committed, not pushed (the user asked for the other three; this state was ours),
  pencil = changed, yellow star = new (staged or not), red ! = conflict; a folder shows the most
  pressing mark inside it, ignored files none. "Pushed" means on any remote-tracking branch: an
  upstream with `branch.ab +0` asks nothing more, otherwise `git log HEAD --not --remotes` names the
  files of unpushed commits (a repository without remote branches has nothing pushed, and isn't
  walked). A refresh is `git status --porcelain=v2 --branch`, `git ls-files` (tracked = not ignored),
  then that, chained (`GitLook`). `watchGit()` (on every folder open) asks git for the work tree and
  .git folder, watches .git for index/HEAD rewrites (a commit or add in any terminal), and
  `refreshGitStatus()` also runs after saves, source syncs, window activation and every 5 s while the
  window is active (a push only shows that way: remote refs aren't watched). One refresh at a time;
  paths are mapped from the work tree's top to the tree's spelling of the project root. Rows are
  striped always (`kevc-row-odd` on the list's own row widget, the item child's parent, kept up to
  date from the list item's `position`, which changes without a rebind when a folder above opens).
- **Signals**: SIGTERM, SIGINT and SIGHUP close the window as its close button does, without asking
  about unsaved files, so every child process is stopped. js-debug starts its watchdog in a session
  of its own under Vite; while it lived Vite waited for its debugger and never exited, which is why
  ManagedProcess signals descendants too (core/ProcessTree, read before signalling).
- **Panes**: the middle column (editor + bottom dock) can't be shrunk below its minimum; GTK would
  draw it at that width anyway, cut off on the left. The docks give way.
- **Async safety**: callbacks from gdb/LSP/processes capture a `weak_ptr` token, never raw `this`
  alone (`sigc::track_obj` only protects sigc slots, not `std::function`). TerminalPane holds a
  reference of its own to its VteTerminal, dropped last in its destructor: a VteTerminal disposed with
  a child running kills it and emits child-exited on the spot, which reached MainWindow's onExit
  handlers after the window was gone (a segfault on quitting with a program in the Run tab). BackgroundJob's posts may
  capture `this`: they're dropped once the job is cancelled, and its owner's destructor cancels it.

## GUI testing (important)

- Never send synthetic input to the user's real display (:0). Run `Xephyr :5 -screen 1400x950` and
  start the app with `DISPLAY=:5 GDK_BACKEND=x11 XDG_CONFIG_HOME=<tmp> XDG_CACHE_HOME=<tmp>` so test
  runs don't touch the user's panel layout or caches. Drive it with python-xlib XTest; screenshot with
  `root.get_image`. No window manager in Xephyr: windows open at (0,0), focus follows the pointer.
- Popovers that don't grab (QuickSearch's list) misbehave without a window manager: focus follows
  the pointer onto the popup and the main window loses focus. Run `DISPLAY=:5 metacity --replace
  --sm-disable` inside Xephyr for those tests (always with DISPLAY=:5: never replace the user's WM).
  With it the window is decorated and offset, so take coordinates from a screenshot.
- Xephyr can be left with Ctrl/Alt held (a press on the real desktop whose release went elsewhere):
  every click and key then arrives modified (the pointer's mask reads 12). Release the modifiers with
  XTest KeyRelease before a run.
- Never trigger file dialogs (Ctrl+O, Browse…) in tests: GTK routes them through the desktop portal,
  so they appear on the user's real screen and block the app. Open projects via the command line.
- Don't press F10/Open in Browser on web projects in tests (it opens the user's real browser).
- Drag panel tabs with an XTest press, small motion steps and a release (see a scratch `drag.py`);
  dropping on the bare desktop is safe now that panels use their own drag (see Docking).
- The app picks its own theme, so tests look like the user's desktop without extra setup. Don't set
  `GTK_THEME` in tests: it overrides the app's choice.
- Stop test instances by their command line (the test project path), never by name (`pkill kev-cpp`,
  `pgrep -x gdb`): the user may have their own Kev-C++ or gdb running.
- Kev-C++-in-Kev-C++ tests (G4): use a copy of the repository, never the real one (the designer
  writes files and F9 builds there). docs/ROADMAP.md's G4 section has the recipe; refresh the copy
  with `rsync --no-times`, or ninja keeps objects built from an earlier test's edits.
- JavaScript debugging tests: delete `$XDG_CACHE_HOME/kev-cpp/debug-browser-profile` before a run.
  Chromium restores the tabs of a session it didn't close, and a restored page whose Vite still runs
  hits the same breakpoints (live counts double).

## State and known gaps

All seven planned milestones are done (projects, build/run, options & packages, IntelliSense,
debugger, dev server) plus docking panels. Not done yet: the bundled TypeScript dev server (projects
without Vite) can't resolve npm packages; floating panel window positions aren't remembered (GTK 4 can't
position windows; the user doesn't mind); G4 step 5 (designer gaps its own windows showed). Every
window, dialog and panel of Kev-C++ is a .ui file now, the main window included.

Roadmap: docs/ROADMAP.md. Done: M0 (foundations), W1–W5 (web/SvelteKit, including server and
browser debugging, checked end to end) G1–G3 (GTK designer: model, preview, properties; palette, drag and
drop, signals; gtkmm/C code, GTK 4 app templates). Now: G4 (Kev-C++'s own windows in its designer;
the user's goal is to develop Kev-C++ entirely in Kev-C++). Then S1 (STM32). Each milestone gets its
own plan first. U1 (one project type at a time, fit and finish; docs/ROADMAP.md) is done: what shows
per project type, the web build group and icons, the bottom dock and the fit-and-finish list. Its
four decisions took the recommended option each, since the user said "let's do the work" without
choosing; they're listed there in case one is turned round.

## Conventions

C++20, 4-space indent, `kevc` namespace, member suffix `_`, comments explain *why*. New logic goes in
`src/core` with tests whenever it can be GTK-free. Commit messages end with the Co-Authored-By line.
