# <cp>Twitch Integration</c>

Simple Twitch stream alerts directly inside Geometry Dash.

---

#### NOTE: CURRENTLY <cr>DOES NOT</c> SUPPORT WEBSOCKETING YET.

So subs/resub/bits/cheer messages will not show (for now)

---

## Currently supports:

- <cy>Subs</c>
- <cy>Resubs</c>
- <cy>Gifted subs</c>
- <cy>Bits/cheers</c>

---

## Setup:

Create an app in the <cp>[Twitch Developer Console](https://dev.twitch.tv)</c>.

When creating the app, if it asks for an <cy>OAuth Redirect URL</c>, just input anything... like <ca>http://localhost:3000</c>. It doesn't matter.

Use the app <cy>Client ID</c> in the mod settings.

Required scopes:

- <ca>`channel:read:subscriptions`</c>
- <ca>`bits:read`</c>

---

All done! Should be ready to go.

---

### <cr>Any issues?</c>

Contact me on discord: *jonno_aus* or [open an issue on the GitHub repo](https://github.com/jonnoAUS/Twitch-Integration/issues/new)