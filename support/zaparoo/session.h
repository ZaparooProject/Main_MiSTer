#pragma once

// A session started by hand. Scripts/zaparoo_frontend.sh stops the Main that is
// running and starts this one in its place with ZAPAROO_SESSION=1, so the
// frontend can be used without a main= line in MiSTer.ini. The environment
// survives the re-exec of every core load, and a reboot always ends it.

// Decides, once per process, whether this Main keeps running although
// MiSTer.ini names another one. Called only when it does.
bool zaparoo_session_keeps_main(void);
bool zaparoo_session_active(void);

// Ends the session. The next menu load is the stock menu core, and the
// process it starts hands over to the Main that MiSTer.ini names.
void zaparoo_session_end(void);
bool zaparoo_session_ended(void);
// Takes the end back. Only before the hand-back.
void zaparoo_session_resume(void);

// Loads the stock menu after the session ended, once. Does not return when it
// works. Call only on the menu core with nothing holding the screen.
void zaparoo_session_hand_back(void);
