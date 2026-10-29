// KWin (Plasma 6) script for 'tools/winref.sh demo': moves the windows whose
// resource class contains CLASS to the output named OUTPUT, makes them
// fullscreen there and focuses them. winref.sh substitutes both before
// loading it.
const want = "OUTPUT";
const cls = "CLASS";
const target = workspace.screens.find(s => s.name === want);
if (target) {
    for (const w of workspace.windowList()) {
        if (String(w.resourceClass).toLowerCase().indexOf(cls) < 0)
            continue;
        w.fullScreen = false;
        workspace.sendClientToScreen(w, target);
        w.fullScreen = true;
        workspace.activeWindow = w;
    }
}
