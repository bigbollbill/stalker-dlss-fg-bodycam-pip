# Tetris Inventory project visualizer

Run `python serve.py` in this folder, then open [http://127.0.0.1:8765](http://127.0.0.1:8765). Python 3.10 or newer is sufficient. Press Ctrl+C to stop the server. Use `--port 8766` if the default port is in use.

The first trace follows an accepted item drop into the test crate in the Lua POC. Choose a step to see what changes and open the matching file and highlight in the current checkout. This is a guided source trace. It does not attach to the game or read a live save.

The server listens only on loopback. The viewer supports both the published hotfix checkout and the two-repository development layout. The tool serves the sources referenced by the trace and its own page assets.

To add a trace, copy the existing entry in `trace.json` under a new key and edit its title, description, and steps. Use a unique URL-safe ID for each trace and each step within it. Each step names a repo (`lua` or `engine`), a relative path, a unique source anchor, and an excerpt length. The viewer resolves anchors against the current files and reports any missing or ambiguous matches. A trace picker appears when the file contains multiple traces.
