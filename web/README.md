# The control page

The page Parker serves at `http://parker.local/`: `app.js` and `app.css`, built into the program by ESPHome's web
server (`js_include` and `css_include` in `parker.yaml`) and served as `/0.js` and `/0.css`. There is nothing to
install: the page talks to the board through ESPHome's own event stream and buttons, by entity name, so renaming an
entity in `parker.yaml` needs the same change in `app.js`.

The page reads entity states and gets no device logs. **Sound** shows the microphone switch. Anyone can
switch it off. Hold both pads at the garage for 5 seconds to enable it or to make other protected changes.
The workshop locks after 10 minutes or on restart. The board checks the lock for each protected control.
Firmware updates also require a new code at each unlock. The setup password and update code appear on the
eyes and in the USB serial log only. Neither appears on the control page.

Open the page only at `http://parker.local/` or the board's IP address. Parker refuses router names such
as `parker.lan` with HTTP 403. Scripts that send commands read `/control-key` with GET
and send the result in the `X-Garage` header on each POST. The value changes at each restart.
This helps keep other sites from sending commands. Anyone on the local network can read it.
See [Using Parker](../docs/README.md#the-workshop).

Open the page with `?demo=1` (for example `http://parker.local/?demo=1`) for a pretend Parker that moves nothing.

| | |
|---|---|
| `app.js` | the tabs Play, Lights, Sound and Workshop, the page for small hands (`#kids`), and the demo |
| `app.css` | its look |
