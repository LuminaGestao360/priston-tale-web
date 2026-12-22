# Login form in the page

The game has one hidden text box (`hTextWnd`) for the ID and the password, and learned which one was meant from a click on boxes 17 pixels tall. A click it missed (a slow phone, a picture that changed size) put the ID in the password or the password in the ID.

In the browser the page has the form (`src/game-page-site/entrar.js` in the site's repository) and the game only logs in. All of it is in `HoOpening.cpp`, under `PT_WEB`:

- `_PtWeb_LoginForm(1)`: the game stops drawing its login panel and buttons and stops reading keys and clicks for them. Without this call (another page) the old screen works as before.
- `Module.ptLoginSend = { id, pw }` and `_PtWeb_LoginGo()`: both texts at once, 1 to 30 printable ASCII letters without spaces; answers 1 when accepted. The login starts on the next frame. A login still waiting for its answer is dropped for the new one. The first server of the list is then picked by itself, as in `sair.md`; if it refuses, the game's own server list is there.
- `_PtWeb_LoginState()` writes `Module.ptLogin = { screen, busy, error, tries, typing, name }`. `screen`: 0 opening film, 1 login, 2 server list, 3 leaving the login, 4 character screens, 5 typing a new character's name, 6 the world. `error`: the last refusal (`ERROR_*` in `HoOpening.h`), 0 after a new login starts.
- `Module.ptLoginName` and `_PtWeb_LoginName()`: the whole name of the new character, for phones, which have no keyboard for the game.
