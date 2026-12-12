# The control page

The page Parker serves at `http://parker.local/`: `app.js` and `app.css`, built into the program by ESPHome's web
server (`js_include` and `css_include` in `parker.yaml`) and served as `/0.js` and `/0.css`. There is nothing to
install: the page talks to the board through ESPHome's own event stream and buttons, by entity name, so renaming an
entity in `parker.yaml` needs the same change in `app.js`.

Open the page with `?demo=1` (for example `http://parker.local/?demo=1`) for a pretend Parker that moves nothing.

| | |
|---|---|
| `app.js` | the tabs Play, Lights, Sound and Workshop, the page for small hands (`#kids`), and the demo |
| `app.css` | its look |
