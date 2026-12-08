# Changelog

## [Unreleased]

### Added

- Mini player (version 5.3.2, build 60302): R3 in the video player keeps the video playing in a small frame (384x216) while you browse Home, Search, the side menu pages and Settings. The right stick moves it, R3 opens it full screen again from the same point and L3 closes it; it also closes when the video ends. In the mini player the video plays at 480p (or 360p when there is no 480p) and goes back to the chosen quality when expanded; a video without 480p or 360p, and Music or Shorts, can't go mini. Opening another video leaves the mini player. PC: P = R3, O = L3, I/J/K/L = right stick.
- Update reward (version 5.3.1, build 60301): the first launch of each new version gives +100 XP once per account (`upd_build` in the progress file; signed out, it is given at the next sign-in). The Home update notice is now a larger card with a turning gold border, a pulsing gift, sparkles, "Update and earn XP!" and a gold "+100 XP for updating" chip; it stays 20 s. The update panel shows the same chip next to the version, and "Thanks for updating!" shows the reward. The "+100 XP" toast is not merged with other XP.
- Achievements and weekly missions (version 5.3, build 60300): a new **Achievements** tab in Progress, right after Profile.
  - Three weekly missions, picked from the week and the player id (easy +40, medium +60, hard +80 XP): watch minutes, watch videos, open the app on several days, reach the daily goal, earn XP. Finishing all three gives +50 more. They renew every Monday.
  - 21 achievements, once each (+25 to +100 XP): videos, minutes, best streak, level, daily goals, invited friends, using a friend's code, a perfect week, 10 missions, equipping an item and a holiday gift. Locked medals show their progress as a ring; the selected one shows its name, goal and progress. Achievements already earned before 5.3 are given on the first launch.
  - Mission and achievement toasts show the achievement name and are not merged with other XP.
- Invite code keyboard (version 5.3): the code is typed on an on-screen keyboard with the 32 valid characters (A types, X deletes, Y clears) and is sent on its own when the 8 characters are in. It can also be typed on the phone through the QR code next to the keyboard.
- The ranking always uses the account name; the Y "Use a nickname" switch in Profile is gone (the random nickname is only used when the account name has no valid letters).
- Ranking server: every player shows in the tables from the start, also with 0 points (the weekly table lists those who played this week).
- The release zip now unpacks to a **Tube360 Ultra** folder (test packages: `Tube360 Teste`).
- Invitations (version 5.2, build 60200): a new **Invite** tab in Progress.
  - Each player has an 8-character invite code made from the first 40 bits of their ranking id, without 0/O or 1/I.
  - A new player enters a friend's code with the D-pad (↑↓ change the character, ←→ move, A sends, X clears) during their first 14 days in the ranking. The friend gets +150 XP and the new player +100 XP, once per player, up to 20 friends per code, and never your own code or one back and forth.
  - The server adds the gift to the ranking row; the console adds it when the next `/v1/submit` reply carries the new gift total (`server/rank/migrate-5.2.sql`, new `/v1/refer`).
  - The Progress item in the side menu stands out: golden trophy with a breathing halo, a wave every 4 seconds, sparkles, the level on a badge, a golden label and a NEW tag until you use invitations.
  - PC tests: `XT_RANK_SUBMIT` and `XT_RANK_REFER` fake the server replies (`|` stands for a tab).
- Progress 5.1 (version 5.1, build 60100):
  - Level chip in the Home header, next to the logo: level ring, rank, XP bar with a counter, streak and weekly position. When you earn XP the counter climbs, a "+N XP" floats beside it, and a level-up adds a burst of rings and rays plus a banner under the chip with what was unlocked. Holiday toasts now appear under the chip instead of covering it.
  - Progress needs a signed-in account. Signed out, the chip and the Progress screen show a lock with a Sign in button. Each account has its own `progress-<hash>.txt`; the old `progress.txt` moves to the first account that signs in.
  - The ranking shows the account name. Y in Profile switches between the account name and the random nickname.
  - 63 items instead of 21, in five sections: 18 app colors (with an animated Rainbow), 15 Home effects (Notes, Leaves, Rain, Pixels, Lightning, Fireworks…), 12 avatar frames (3 for holidays), 12 titles and 6 video bar skins (Classic, Glass and Minimal styles).
  - Ranking rows show each player's frame around the level and their title in color. The server keeps them in two new columns (`server/rank/migrate-5.1.sql`) and still answers 5.0 consoles.
  - PC tests: `XT_ACCOUNT` fakes a signed-in account, `XT_GAIN=ms:xp` gives XP after a delay, `XT_RANK_BOARD` reads the ranking from a file.
- Progress (version 5.0, build 60000): a **Progress** item (trophy) in the side menu, between Phone and Settings.
  - XP: daily visit +10 plus +2 per streak day (up to +14); +2 per minute of video playing (up to 120 a day); +5 per video watched for 3 minutes (up to 50 a day); +10 for the 30 XP daily goal.
  - 99 levels and 9 ranks, from Rookie to Ultra.
  - Daily streak with the current week's days.
  - Unlockables equipped from the **Items** tab: 12 app colors, which change the accent of the whole interface, and 9 Home particle effects. Saved in `progress.txt`.
  - Holidays that everyone sees by date, with their own Home particles, a greeting, double XP and a +30 gift once a year: New Year, Valentine's, Women's Day, Children's Day, Mother's Day, Father's Day, Love & Friendship, Halloween, Men's Day and Christmas. They can be turned off in Items.
  - Welcome panel for new and updated users (+25 XP), then a 5-step guide shown in a corner card (+20 each, +50 at the end). The first steps are opening Settings and changing an option.
  - "+XP" and "Level up!" toasts. During a video they wait until you leave the player.
  - Animations are fewer with reduced animations and turned off with animations off.
- Shared ranking (version 5.0, build 60000): **This week** and **Global top** tabs, read from a Cloudflare Worker + D1 server in `server/rank`. Its address comes from `updates/rank-url.txt` on GitHub or a local `rank-url.txt`.
  - Each console sends only a random id, the hash of a secret key and a random nickname. Y picks a new nickname.
  - The server caps XP growth by elapsed time.
  - Without a server the tabs say the ranking isn't available yet.
- USB notice (version 4.5.9, build 50509): when Tube360 runs from a USB drive (the kernel's image path is `\Device\Mass…` or `Usb…`), Home opens a panel where files and folders fly from a USB stick to a hard drive while the line between them fills, with "Tube360 is on a USB drive", why it matters (cache, downloads and updates are slower or can fail) and three steps: copy the Tube360 folder, paste it on the hard drive, open default.xex from there. It shows on every launch from USB and A or B closes it; there is no "don't show again". It comes before the "Thanks for updating" window. `XT_USB=1` simulates it on PC.
- Cache notice (version 4.5.9, build 50509): when the disk cache (200 MB thumbnails + 480 MB media) passes 90 %, Home opens a panel once per session with the usage in a bar ("632 / 680 MB"), A **Clear cache** (empties both rings and the saved Home) or B **Not now**. Checked every 30 s while Home is free. `XT_CACHE_FULL=1` forces it on PC.

- Sign-in panel (version 4.5.8, build 50508): a QR code for google.com/device next to the instructions, with "Or scan it with your phone" under it, so the phone opens the page without typing the address; the code to enter is still shown beside it. `XT_SCREEN=login` opens the panel for tests.
- From upstream 0.4.1, adapted to Ultra (version 4.5.6, build 50506):
  - Player shelf: ↓ from the player's icon row opens a shelf over a dimmed video with three tabs (LB/RB): **Up next**, **From the channel** (the channel's latest videos, loaded when the shelf first opens) and **Related** (up to 40 suggestions from the same `next` reply, which now keeps 40 instead of 3). ←/→ choose, A plays, ↑ or B goes back to the icons, Start pauses. Up next falls back to the first suggestions when YouTube sends no autoplay video.
  - Channel pages: a verified badge next to the channel name, the channel description under "@handle · subscribers · videos", and on Videos and Live a sort row (**Latest**, **Popular**, **Oldest**) switched with LB/RB; it loads the matching chip of YouTube's own channel page and goes back to Latest when the tab changes. The row only appears when YouTube offers the sort.
  - **Live** chip on Home (after Subscriptions, or after All when signed out): live streams of your subscriptions, read from the first 4 pages of the Subscriptions feed and kept only with YouTube's explicit LIVE mark (`yt/live.hpp`); upcoming premieres and Shorts never count. Signed out, it explains how to get it.
  - Vertical Shorts player: a Short opens upright in the centre (full height) with the channel and title below, a thin progress line, and side actions like on the phone (**Like**, **Dislike**, **Comments**, **Channel**). ↑/↓ (or LB/RB) go to the previous/next Short; → moves focus to the actions, ↑/↓ choose, A runs one, ← or B goes back to the video. A or Start pauses, LT/RT change the video volume, B leaves. The queue is the Shorts of the page the Short was opened from (Home chip, search, a channel's Shorts tab…) in its order, then any related Shorts YouTube marks as such; at the end of a Short the next one starts, and the last one repeats. Comments open in the usual panel. Arabic mirrors the actions to the left.
  - YouTube Music rework. Tabs **Home**, **Explore**, **Library** and **Search** (LB/RB switch them from anywhere on the page). Home opens with the mood chips as pills and draws each shelf in its own style: square cards, compact two-line rows for quick picks, wide cards for mixes, and pills. Explore shows new releases, moods and genres and trending songs. Library, when signed out, asks you to sign in. Music search has six filters: All, Songs, Albums, Artists, Videos and Featured playlists. Artwork is requested at the card size. Members-only tracks show a green line under the text.
  - A single song starts playing right away with its radio as the queue, titled "Mix of …".
  - New **Now playing** screen, with the side menu over it:
    - Song/Video switch (View); Video plays the music video in the cover area.
    - Seek bar: ←/→ jump 10 s. Buttons: previous, −10, play/pause, +30, next, like, dislike, repeat (off/all/one), shuffle and sound output (TV or speaker, like X in the player).
    - Tabs **Up next**, **Lyrics** and **Related**, switched with LT/RT. In Up next, A jumps to a track and View moves a track. In Related, A plays that song's radio and X adds it to the end of the queue.
    - **Autoplay** switch: at the end of the queue it continues with the radio of the last song.
    - LB/RB go to the previous/next track and Start pauses. On a 4:3 screen or with large text the buttons wrap to two rows. Arabic mirrors the layout.
- From upstream 0.4.1, adapted to Ultra (version 4.5.5, build 50505):
  - Exit confirmation: the power icon in the side menu and View on Home ask "Quit Tube360?" (A quits, B stays).
  - Video volume (Settings → Sound → Video volume, `volume=0..100` in steps of 5): scales the player's gain, also with the sleep fade and on the TV.
  - Three text sizes (Settings → Appearance → Text size: Normal, Large, Larger; `text_size=0|1|2`, the old `large_text=on` reads as Large). SD screens start at Large.
  - Video cards on Home and the public feeds show the channel, views and upload date, and the duration when YouTube sends it.
  - History grouped by day (Today, Yesterday, …) and a **Your videos** shortcut in the Library for the signed-in account (`myVideosId` rule, optional in older signed rules).
  - Members-only videos play: the `n` challenge of the TV links is solved with YouTube's own TV player script in an embedded QuickJS-ng engine (MIT, `client/third_party/quickjs-ng`), and the account `/player` call carries the player's `signatureTimestamp`. A 403 first retries the same link, then renews it once; only then the members message appears. Rules gain optional `tvPlayerPath` and `nsig` (0 turns it off). Members-only live streams by segments are not included.
  - Phone remote: the phone page has Play/Pause, Volume − and Volume + (hold to repeat) besides the D-pad; volume changes are saved and shown as a toast.
- Changes from every skipped version: updating from an older version (for example 4.4 → 4.5.3) now lists what changed in each version in between, newest first, with the version number as a title. The update menu shows "What's new · N versions" (Y expands, ↑/↓ scroll, with a scroll bar), and so does the thank-you window after restarting. The list comes from `updates/history.json`, signed separately with the app key (`tools/update-history.py add updates/app.json`, then `tools/sign-updates.py sign updates/history.json`); `app.json` is unchanged so older versions keep reading it, and without a valid history the menu shows the manifest notes as before.
- "Thanks for updating!" window: the first time a newer version opens (`seen_build=` in settings is lower than the build; a fresh install only records it), Home shows a panel that springs in with spinning rays, a beating heart, a self-drawing green check, orbiting sparkles, the new version in a shining chip, the release notes saved when the update finished downloading (`update-notes.txt`, removed after showing) and confetti. A or B closes it, X ("More confetti") fires another burst with a sound, ←/→ move the spring focus.
- "Restart now" in the update menu once the update is ready (B "Not now" keeps the old behavior): the app shows "Restarting…", closes cleanly, hands the GPU back and launches `default.xex`, which installs the downloaded version and opens it. On PC the app just closes.
- 75 fps (beta) in Settings → Display → Frame rate, with an amber warning and a toast: not approved, not recommended, the console works harder and can overheat. The Xbox 360 video driver only presents with vsync and the console sends 60 Hz to the TV, so the screen still shows at most 60.
- Frame rate (Settings → Display → Frame rate, `fps=30|45|60`, default 60): caps how many frames the interface draws. 30 frees the console for video decoding and runs cooler, 45 is a middle ground (on a 60 Hz TV it alternates one and two refreshes, so motion is less even) and 60 is the smoothest (vsync, as before). The limiter waits for a fixed deadline per frame so the rate does not drift, and restarts from now after a slow frame instead of catching up. Applied live; the automatic reduced-animation mode and the performance monitor's warning color now compare against the chosen rate. The row shows a preview with the three options, a ball moving at that rate and a strip of 60 Hz refreshes with the ones that get a new frame lit.
- Animated update menu (version 4.5.0, build 50500), matching `mockups/actualizaciones-animadas.html`: the panel springs in with an aura and a light running around its border in the color of the state, a state pill and "installed → new" version, and an illustration per state (radar sweep while checking, a floating gift whose lid pops for a new version, a progress ring while downloading, a purple shield with a scan line and a self-drawing check while verifying, a green check with confetti when ready, a crossed-out wifi when offline and a shaking X on errors). Chips for size, signature and version, release notes as a cascade list (Y shows all), a four-step tracker (download, verify signature, save, install on restart), a striped progress bar with MiB, speed and time left, and big buttons with a spring focus (←/→), breathing and a ripple on press; B while downloading asks before cancelling. The Home notice slides in with a ringing bell and a blinking LB.
- Update sounds that follow Settings → Surround sound: opening, new version found, a tick every 10 % that rises in pitch, ready (chord plus sparkles), up to date, error and cancel, in the Classic or Bubble theme (silent when navigation sounds are off). Notes have positions: Stereo pans them gently, Wide pans fully with a 14 ms Haas echo, 3D headphones add interaural delay, head shadow and a darker sound from behind, and 5.1 places them between the real speakers so the "ready" sparkles circle the room (center → rear → front) with low thumps on the subwoofer. Navigation sounds now use a stereo stream in the stereo modes.
- Grouped Settings with three animated layouts (Settings → Appearance → Settings layout, `settings_layout=tabs|categories|tiles`, default tiles): the 29 rows are split into seven groups (Account & app, Playback, Sound, Home, Appearance, Display, Storage). **Tiles**: big colored cards in a 4 + 3 grid with the group icon, row count and a summary of your current values; the focused card grows on a spring, a shine crosses it and it sinks on A, and the group opens as its own page with a band in its color. **Categories**: a column of groups with summaries; A opens the group, the column shrinks to icons and the rows slide in beside it. **Tabs**: a pill bar switched with LB/RB that stretches as it slides, rows entering from the side of the switch. LB/RB also switch groups inside Tiles and Categories. Rows enter in a cascade, the focus bar is a spring that squeezes on A, values hop when changed, and group icons animate (sound waves, twinkling stars, gauge needle, bouncing house and disks). Rows without their own preview show a panel with the group icon and value; the layout row shows a live miniature. Previews are now 440 px wide so the values beside them stay visible. Everything still goes straight to its target with Animations off.
- Over-the-air updates for Tube360 Ultra: the app checks the signed `updates/app.json` (+ `.sig`) on `samueljoseramosgomez/tube360-ultra` main, shows the release notes (optional Spanish `notes.es`, `sign-updates.py manifest --notes-es`) and downloads the new `tube360.xex` from the GitHub release; the launcher swaps it in on the next start and rolls back if it fails to boot. App updates use the fork's own Ed25519 key (`appKeyHex`); rules keep the upstream key. Only `tube360.xex` is replaced, not new asset files. Build id 50404, version 4.4.0.
- Startup intro (Settings → Startup intro, `intro=off|particles|rings|warp|sweep|orb|tv|bounce|fireworks|random`, default color sweep): eight pre-rendered 4-second videos (`intro-1.mpg` … `intro-8.mpg`, MPEG-1 720p30 + MP2, ~16 MB in all) played full screen when the app opens, then faded into Home. The sound is binaural 3D (HRTF) baked into stereo, so it surrounds headphones or a stereo TV in any sound mode. A, B or Start skips; reduced or off animations skip it. The Settings row previews the chosen video inside the frame, muted on arrival and with sound after a change. The videos are rendered from `mockups/intros-animadas.html` (`?render`).
- The fork is now called Tube360 Ultra. An animated ULTRA badge follows the name on Home, with seven styles in Settings → Ultra style (`ultra_style=rainbow|red|type|gold|xbox|wave|glitch`, default rainbow) and a live preview: rainbow pill, YouTube red with a spark, typewriter, gold superscript, Xbox green with an orbit, color wave and RGB glitch. Each has its own entrance, replayed when you change it, and stays still with reduced animations.
- More sound modes for two-channel setups (Settings → Surround sound now cycles Stereo, Wide stereo, 3D headphones and 5.1; `audio_channels=stereo|wide|3d|5.1`), in `client/src/audio_spatial.hpp`. Wide stereo boosts the side signal above 200 Hz while the middle (voices) and bass stay put, with no delay. 3D headphones takes the 5.1 upmix and places the five virtual speakers around the head (center 0°, fronts ±30°, rears ±110°) with the Brown–Duda spherical head model (interaural delay up to ~0.66 ms and a first-order head-shadow filter), duller rears and two short room reflections per ear. Both have a peak limiter instead of hard clipping. The row has an animated preview (room seen from above with the speakers of each mode).
- 5.1 surround sound (Settings → Surround sound: Stereo or 5.1; `audio_channels=stereo|5.1`, default stereo). The Xbox always mixes 6 channels, but stereo used to reach only the front speakers. Now the player's stereo is spread per frequency band (2048-point STFT, `client/src/audio_upmix.hpp`): what is equal and coherent on both sides (voices) goes to the center and leaves the fronts, sounds panned to one side stay on that front speaker, diffuse sound (reverb, crowd) also goes to the rear speakers 10 ms later, and bass below ~120 Hz goes to the subwoofer. The 46 ms of upmix delay is counted in the player clock, so lip sync holds. Navigation sounds use the 6 speakers too. Switches live; on the Xbox, set the dashboard digital output to Dolby Digital 5.1.
- SponsorBlock categories are configurable in Settings → SponsorBlock: sponsor, self-promotion and subscribe reminder (on by default), plus intro, outro/credits, preview/recap, hook/greeting, filler/tangent and non-music parts. A toggles each one; the playing video refetches with the new set. Saved as `sponsorblock_categories=` (API names, or `none`). Requests still send only the four-character hash prefix and list just the enabled categories.
- Voice search from the phone: the Search screen shows a QR code for a small page served by the console on the local network (port 8135, falls back to 8136–8139). The phone dictates with its own keyboard microphone and sends the text; the console only receives text. A per-launch six-character code is required, queries are capped at 200 bytes, and requests wait while a video is playing. Inbound connections on Xbox still need a console check. QR encoder in `client/src/qr.hpp`, checks in `bench/phone-search/`.
- Navigation sounds (Settings → Navigation sounds: Off, Classic, Bubble; `ui_sounds=off|classic|bubble`): synthesized once at startup (~320 KB), on their own SDL stream, silent during video. The search keyboard has its own key, space, delete and search sounds.
- Selector style (Settings → Selector style: RGB or Classic white; `selector=rgb|classic`, default RGB): an animated rainbow border with glow that slides between video cards, search results, channels, Shorts and the Home category chips, with a pulse on A.
- Player bar styles (Settings → Player bar style; `player_bar=classic|android|glass|minimal|x360|neon`, default Classic) with a live miniature preview while choosing: Android (Material 3 Expressive wavy progress that flattens on pause, large tonal play button, time pill, tonal focus), Glass (frosted video blur with a light veil and border), Minimal (no islands, thin line, growing focused icon with an underline), Xbox 360 (green glossy progress, silver islands, green focus) and Neon RGB (running rainbow progress with glow and a rainbow focus ring).
- Android bar color (Settings → Android bar color; `android_color=pink|red|blue|purple|rgb`, default pink): Material tonal palettes for the wave, play button, islands and focus; RGB cycles the tone and paints the wave as a rainbow. The row is locked unless the Android style is selected, and it shows the live preview.
- Interactive Android player bar, matching `mockups/barra-android-interactiva.html`: vector icons generated from the mockup SVGs (`tools/gen-android-icons.py` → `android_icons.hpp`, drawn as antialiased round-cap strokes in a single draw call) with the mockup's micro-animations (gear spins, speaker waves, moon stars, thumbs hop/drop, typing dots, gauge needle sweep, captions blink, channel ring pulse, repeat spins on press); the focused button opens into a pill with its name on a springy width while the others make room and neighbors grow like a dock; tonal play button that rounds and gets a ring when focused; time pill; ripple and ♥ ✦ • ♪ ♫ particles on press; the whole bar bounces at either end; the progress thumb shortens when paused. All six player bar styles now use this same bar with their own skin (Classic white pill on the blurred islands, Glass frosted pill, Minimal label with an underline and no background, Xbox 360 glossy green pill on silver, Neon dark pill with a rainbow ring; particles and ripple in each style's color). The old sprite icons and per-icon motions of the bar were removed. Bar items keep a 44 px minimum width while a pill closes, so neighbors never overlap.
- Selector style shows its own live preview (category chips and video cards with the RGB or white ring).
- Search suggestions: sliding selector (RGB or Classic), the typed part dimmed and the rest in semibold, → completes a suggestion into the search bar without searching (focus stays on the refreshed list), X removes a recent search, rows slide in as a cascade, and completing has its own sound.
- Animated UI: sliding category chips with smooth row scrolling and animated loading dots, player bar with a spring focus circle, per-icon motion and a fading tooltip, sliding selection bar and scrolling in Settings, spring-loaded side menu with per-icon animations, sliding focus in the SponsorBlock panel, and 3D search keys that sink when pressed (also for X, Y and Menu shortcuts and the PC keyboard).
- Animated comments, matching `mockups/comentarios.html`: a side panel that slides in from the right with the video still visible; comment cards with letter avatars, Pinned and creator-heart badges and a creator pill; a spring selector (RGB or Classic) that hugs the opened card; A loads and shows replies in a cascade (A again hides them); LB/RB switch between Top and Newest with a sliding pill; pulsing skeleton cards while loading; the next page loads by itself near the end and is appended; long comments scroll inside the card; scrollbar, position counter and navigation sounds.
- Animated sleep timer, matching `mockups/temporizador.html`: a dial whose ring fills with a spring, a moon that lights up (floating "z z z" while active), the eight options as 4×2 chips with the RGB/Classic selector and a green dot on the active one, the exact turn-off time (when the system clock is set), a live countdown after A (the panel stays open with a ripple and a toast), a red pulsing 60-second warning (A +15 min, B cancel) and a fade to black while shutting down.
- Animated "Up next", matching `mockups/a-continuacion.html`: the panel rises with a spring, a countdown ring fills around the ▶ on the thumbnail (with a top bar and a red number that beats in the last 3 s), the title slides in line by line, and three more suggestions from the same YouTube reply (TV pivot tiles or web end screen, with duration and channel) sit in a row. ←→ move the selector between them and pause the countdown (it resumes 4 s after the last press); A on a suggestion makes it the featured one, A on the featured one zooms its thumbnail to full screen and plays; X replays the video that ended.
- Animated Quality and Speed panels, matching `mockups/calidad-velocidad.html`. Quality: rows with sharpness bars, HD/AUTO tags, a green dot on the active mode, a spring selector, a pulsing live resolution, a pixelated preview of the video thumbnail at the chosen height and estimated meters for decoding load on the Xbox and data per hour. Speed: a rolling number with Normal/Slower/Faster, a slider with the eight speeds and a spring knob (RGB ring or white), and how long this video lasts at that speed and how much time you save. Both stop at the ends with a bump sound and show a toast when applied.
- Video downloads: **Menu (Start) → Download video** on any video card queues it; a background worker saves the same H.264 video and audio streams the player would use at the configured quality (`dl-<id>.v`, `dl-<id>.a` and the `downloads.txt` index beside the app, so it works from the HDD or a USB drive without creating folders). It downloads one at a time in 1 MiB ranges, resumes after closing the app, renews expired YouTube URLs and pauses while a video plays. Home has a **Descargas** row with progress, status and a green check on finished videos; finished videos play from disk (no YouTube request, also offline) through a file-backed range transport. The same menu entry cancels, deletes or retries. Files are limited to 1.9 GB each (32-bit seek on the console).
- Download button in the player bar, right after the time (all six bar styles): it sits between Play and Captions in the bar navigation, shows a down arrow, a progress ring while queued or downloading, a green check when done or a red "!" on failure, and its tooltip tells the state ("starts when you pause or leave the video" while a video plays). A queues the current video.
- Disk cache, up to ~700 MB beside the app (Settings → Cache shows the size; A clears it): fixed-size ring files whose records carry a key hash and size so a stale index or power loss only causes a miss. 200 MB of decoded thumbnails and banners (no download or JPEG decode on revisit; the account picture is not cached); 480 MB of 512 KiB-aligned video/audio chunks written through while playing (recently watched videos and seeks reuse them); Home is saved and shown immediately at launch, then refreshed, and stays when offline. Prefetch: when Up next appears or a Home video stays focused for 1.5 s, a low-priority background thread resolves the player response (kept in memory until it expires) and caches the first ~3 MiB of video and 512 KiB of audio; on PC a prefetched video opened in 5 ms instead of 2–3 s. Prefetch and downloads pause while a video plays.
- Settings previews, matching `mockups/config-previas.html`: Videos per row (Home grid with 3 or 4 cards that pop in), Large text (a card and menu with the real fonts), Picture size (a 4:3 video inside a 16:9 TV, letterboxed or filled with the cropped bands marked) and Animations (three cards with the selector moving on its own, showing exactly what each level keeps).
- More Settings previews: Default quality (a pixelated scene at the chosen height with estimated Xbox load and data per hour), Language (menu items and a button in that language, right-aligned in Arabic), Sleep timer (dial with the moon and the exact turn-off time), Show Shorts (the Shorts row shrinks away when hidden), SponsorBlock (a sample bar with colored segments that skips by itself, shows the Skip button or does nothing), Navigation sounds (speaker with pulsing waves, rising bubbles or muted) and Cache (stacked bar of thumbnails, video and free space of 700 MB).
- Performance monitor (Settings → Performance monitor: Off / Compact / Full; `monitor=off|compact|full`), matching `mockups/monitor-rendimiento.html`: a corner panel over every screen with FPS and frame time, CPU by task (video decoder incl. FFmpeg workers and frame copy, and interface work per frame; the Xbox does not expose per-core time), exact GPU time per frame from GPU timestamps (only queried while the monitor is on), RAM (Xbox: physical used/total from MmQueryStatistics; PC: this process) with thumbnails and text caches, dropped frames, a 20 s CPU graph and a tip on what to improve. Numbers update twice a second and a `monitor:` log line is written with them.

### Changed

- Settings, cache (version 4.5.9, build 50509): the size shows the real total, 680 MB (200 MB thumbnails + 480 MB media), instead of 700 MB.
- Update menu (version 4.5.8, build 50508): right after a download, **Verify signature** stays active for 5 s and **Save** for 4 s, each with its line filling as it goes, before the menu shows the update as ready. The last step is now "Install on reopen", and the ready screen offers **Close Tube360** (A) instead of Restart now, with a note to open it again by hand so the new version is installed; closing shows a short notice and leaves without relaunching. An update that was already downloaded before opening the menu shows as ready at once. `XT_UPDATE_STATE=staged` replays the sequence for tests.
- Frame rate on Xbox (version 4.5.8, build 50508): the setting offers 30, 45 and 60 fps; the 75 fps beta is gone there. The Xbox 360 always outputs 60 Hz (50 Hz in PAL) and only swaps frames on a vblank, so 75 never showed more than 60, even on a faster monitor. A saved `fps=75` reads as 60 on the console; the PC build keeps 75.
- SponsorBlock now skips automatically by default ("Skip automatically (default)"; the skip button is still available). Consoles that still had the old default, the skip button, switch once to skipping automatically when they open 4.5.3; a choice made after that is kept.
- New defaults for a fresh install (an existing `settings.txt` keeps its values): startup intro Color sweep (`intro=sweep`), Ultra style Gold (`ultra_style=gold`), Surround sound Wide stereo (`audio_channels=wide`), Animations Full (`animations=always`), Player bar style Android in red (`player_bar=android`, `android_color=red`) and Navigation sounds Bubble (`ui_sounds=bubble`).
- Fork: error reports are off and send nothing (the report server belongs to the original project); Settings → Error reports shows Off with a notice. The updater still fetches the signed YouTube access rules from the original project, but no longer offers its app builds, which would replace this fork; new fork versions come from this fork's Releases.
- Settings → TV output has a live preview: the 480p/720p/1080p screens to scale, pixels per frame (0.3 / 0.9 / 2.1 M) and the GPU load of each. 720p shows a "Recommended" badge; 1080p shows an amber warning that it uses a lot of resources and can run slow, recommending 720p because the Xbox scales it to the TV at no cost. Switching to 1080p also shows a toast with the same advice.
- Less GPU fill at 1080p (2.25× the pixels of 720p, and the Xenos is limited by per-pixel shader work): the frame background now comes from the render-pass clear (`Gfx::clearColor`) instead of full-screen rectangles; the player had three of them hidden under the video (6.2 M pixels per frame at 1080p). Modal panels (comments, sleep timer, up next, quality, speed) use `panelBackdrop`: once the panel is opaque, the dim veil and the shadow skip the part it covers (`gfx::quadHollow`/`rectHollow`/`rectGradHollow`, same SDF, up to four bands), and the selected comment's RGB ring and glow skip the card's interior. Search drops its 55% full-screen veil and draws the glows at 45% opacity, which gives the same final color. Shapes painted per frame at 1080p: player 7.2 M → 0.9 M pixels, comments 11.8 M → 5.6 M. On PC, GPU time with comments open at 1080p fell from 0.8 to 0.4 ms and the player from 10% to 4%.
- GPU fix for large shapes: since the unified shader computes text, rectangle and ring in every pixel (the Xbox shader compiler has no branches), big rectangles had become expensive (full-screen backgrounds, dim veils and the Search screen glows, which are larger than the screen). Shapes with a quad area above ~200×200 px now go back to `shape.frag`, which is rectangle-only again; small shapes and rings stay batched with text. On PC, GPU time on Search fell from 0.3 to 0.2 ms per frame and Home from ~17% to ~9% of the frame.

- TLS sessions and DNS are shared by every HTTPS connection in the app (catalog, thumbnails, video ranges, downloads, prefetch) through one libcurl share; cookies stay per identity. New connections to a host seen before resume the session instead of verifying the certificate chain again (on PC about 40–50% less CPU per new connection; the saving is larger on the Xenon). A `tls.stats` line every 20 new connections logs the average handshake. Disk persistence of sessions is not included (it is experimental and disabled in this libcurl build).
- The glyph atlas is cached in `cache-fonts.bin` (about 650 KB, run-length encoded; the key covers font files and sizes, text sizes, screen scale and ranges): the next launch reads it instead of rasterizing 17 fonts (PC: 34 ms to 1 ms; the Xenon saves much more).
- The first page of comments (~20) is fetched in the background 8 s after a video starts playing, so the panel opens without waiting; it is dropped when the video changes.

- Animations now has four levels: Full (always, even during videos), Automatic (default: full, reduced while a video plays or when frames run slow), Reduced and Off. The old saved `full` becomes Automatic; Full is saved as `always`. Slow-frame detection now fits a 60 Hz screen (slow below ~40 fps for 2 s, back above ~50 fps for 3 s, startup ignored); before, a 60 Hz console (16.7 ms per frame) never went back to full after one slow moment.

- Smoother panels over a playing video on the Xbox: while any panel is open (comments, quality, speed, timer, up next…), the H.264 worker that 1080p places on hardware thread 0 (the UI thread) moves to hardware thread 1 and returns when the panel closes, so the selector and the RGB ring keep their frame rate. Comment lines and reply lines are laid out once into ready glyph runs (`gfx::GlyphRun`) instead of being shaped and looked up every frame, and the text caches grew from 512 entries/512 KB to 2048 entries/2 MB.

- Xbox 360 performance: shape parameters moved from push constants into the vertices, and rounded rectangles, rings and text now share one shader (`text.frag`), so a whole screen of cards, chips and labels goes out in a few draw calls instead of hundreds (Settings is a single draw). Rings and arcs (timer dial, warning, up-next countdown) are one SDF quad instead of ~100 dots each. Comment text is wrapped once and cached per card; displayed comment text is capped at 4 KB and the list at 100 comments.
- Settings → Animations (`animations=full|reduced|off`): Reduced drops glows, stars, particles and pulses; Off jumps straight to the end of every animation. Reduced turns on by itself while a video plays (H.264 is decoded on the CPU) or after 2 s of frames slower than 22 ms. A `desempenho:` log line every 10 s reports average/max frame time, draw calls, vertices and dropped vertices.

- The SponsorBlock skip prompt now says "Skip segment" / "Segment skipped", since it can cover more than sponsors.
- UI animations follow real time instead of frame count, so they last the same at 30, 60 or several hundred frames per second (unchanged at 60 fps).

### Fixed

- "Thanks for updating" window (version 4.5.7, build 50507):
  - On the console it could stay stuck on its first animation frame (heart and confetti only): the title, version, notes and buttons never appeared, although A closed it. If a frame takes longer than 150 ms, the window now jumps to its final state and drops the heavy effects (rays, ring, glow, stars, confetti); the log records the slow frame.
  - It fits any resolution and text size: the panel height follows the real font sizes, the notes lose rows (scrollable with ↑/↓) until the panel fits the screen, and the buttons shrink their padding when the labels do not fit.
  - A note that wraps onto a second line no longer gets a second bullet.
- Stability fixes from upstream 0.4.1 (version 4.5.4, build 50504):
  - SD TV (480p/576p): Automatic quality no longer opens 720p/1080p sources the console cannot show; the source is capped at 480p (manual qualities unchanged). Live streams fall back to the normal quality if the capped one fails.
  - Video output: SD widescreen uses an 864-wide framebuffer (multiple of 32) instead of 848/852, which crashed; 5:4 monitors stay at 640×480; a kernel viewport that is not a multiple of 32 uses the app's own SD scaler; VGA 1360×768 gets the right aspect. Video keeps its shape on non-square pixels.
  - Startup: if the kernel moves the viewport between choosing the output and opening it, the swapchain is rebuilt once instead of failing after the Vulkan logo.
  - Video sizes such as 854×468 no longer fail on the first frame (safe path): the Cb/Cr planes start at 4-byte aligned offsets in the staging buffer. Downscaling 1080p to 720p uses a wider luma tap and aliases less.
  - Exit: the Library writer thread finishes before `SDL_Quit`, so its mutex/condition are never destroyed while it waits.
  - Music: the queue moves on when the audio queue stalls after the end of a song (1.5 s), and a failed track skips to the next after 2 s (up to 3 in a row).
  - Channel tabs: an HTTP 400 to the TV token is retried without it, and public requests stop sending it for the session.
- Settings: A on "App updates" did not open the update menu, and A on SponsorBlock did not open its settings (also Account, Find speakers and Storage rows): the row highlight read A with `hit()`, which consumed the press before the row could see it.
- Settings: RB switched to the previous group instead of the next one (RB was read twice; the second read was always empty).
- The update notice on Home now closes by itself after 15 seconds, with a countdown bar; LB opens the menu only while it is visible.
- Quality preview: "Automatic" now shows the green "Recommended" pill.
- MPEG-1 decoding with parallel slices could leave the last macroblock of a slice undecoded (green or stale block at the right edge) when it was shorter than 23 bits, common in dark P/B frames: each slice buffer now includes the following start code, so the end-of-slice lookahead matches serial decoding. Verified byte-identical against serial decoding on every frame of the eight intros.
- Desktop: minimizing the window no longer stops the app with a video/GPU startup error (out-of-date swapchain is recreated). A suboptimal swapchain report can still stop the desktop build.

## [0.3.3] — 2026-11-26

### Added

- Shorts are grouped into one row of smaller 9:16 cards in search, Home (public and signed in), Subscriptions, History, Watch later and Library, placed where the first Short appeared. `shorts=row|hide` in Settings (Show Shorts); hiding keeps pagination indexes intact. The channel Shorts tab is unchanged.
- Automatic error reports (#41): the app keeps a durable session marker; after a crash or failed start the launcher sends a sanitized report (IPv4/IPv6, host:port, video IDs, Cast/Wi-Fi names, cookies, tokens and user paths removed) within a 1.5 s bound and shows a receipt code. Opt out with `no-error-reports.txt` or Settings → Error reports. Leaving through the Xbox button or Xbox Home is not a crash: a title-termination callback marks the session clean while the app is healthy, and a stalled app (no progress for 5 s, or 30 s on one startup step) or a fatal error stays reportable. The receiver (`tools/error-reports/`) classifies reports, keeps network/YouTube refusals as counters only, and opens private triage only for crash/startup signatures seen on three installations. [Privacy](docs/PRIVACY.md).
- Org CI: PR builds and tagged release drafts are built inside the pinned public `ghcr.io/revive360/devkit` image, with SHA256SUMS and signed build provenance for the ZIP, 7z and XEX.

### Changed

- Console-only Settings: the PC server row and the notebook/both sleep options were removed; legacy `server=` and `sleep_what=notebook|together|xbox_notebook` values load as console-only. READMEs and the package no longer include PC server instructions or `server.example.txt`; v0.3.2 is the last release with the PC server.
- The sleep timer marks the session clean before powering the console off.

### Fixed

- Search results no longer leave an empty row between rows: a card whose text crossed the footer was dropped entirely (#21).
- Opening a video with the Nest busy (another Cast/Bluetooth app holding it) or silent no longer hangs: after 9 s the video plays on the TV with the existing notice and X retries the Nest; 25 s of tolerance during playback is unchanged (#12).
- Members-only videos opened through the TV account stop at the first HTTP 403 (MP4, HLS, fixed quality) with a specific message instead of retrying with a generic error; ordinary videos still renew their links (#11).

## [0.3.2] — 2026-11-25

### Added

- Watch later and resume without an account, stored beside the app with bounded atomic snapshots, progress bars and confirmed local clearing. Account lists remain separate.
- Local clearing settings show actual counts with units, an explicit empty state and separately labeled storage limits in all four languages.
- Text without a font glyph is omitted in the per-font layout cache before fitting/shaping; Arabic joining/bidi controls and literal question marks are preserved. Emoji-only titles render empty.
- Channel Shorts cards and tab, protocol-relative artwork URLs and JPEG fallback for unsupported ytimg artwork. [Behavior and validation](docs/LOCAL-LIBRARY.md).

- Public search suggestions with debounced/cancellable anonymous lookup, session recent searches in the same list, and Series-style LB filters for type, duration, upload-date period and relevance/view-count order. Typed channel/playlist results open their pages; filtered continuations retain their query/params/language. English, Portuguese, Spanish and Arabic include 4:3/large-text layouts. Current YouTube durations use 3-minute boundaries. Removed legacy upload-date ordering after it was measured being ignored; view-count order worked in real WEB results (see `docs/SEARCH.md`).
- Native H.264 1080p30 decoding uses the measured Xenon VMX kernels, six FRAME workers across HW 0,2,4,1,3,5 and a larger bounded frame queue. Only known 1080p sources up to 30.1 fps omit deblocking; `h264_loop_filter=full` restores the complete filter after restarting the app. Smaller/unknown/high-cadence sources retain full filtering. The isolated decoder median is 22.57 ms/frame. On the owner’s Xbox on 2026-11-25, an action video sustained 30.00 fps without frame loss; football ran at 29.97 fps with one synchronization correction per minute, matching 720p. This does not promise 1080p60. Native 1080p output requires HDMI with 1080p progressive selected in the Xbox dashboard.
- Saved Nest IPs connect directly; metadata discovery runs in the background. Cast clock filtering and bounded picture correction keep Wi-Fi status jitter from changing playback cadence.
- Signed app updates through a separate `default.xex` launcher with startup confirmation and rollback. Migrate by copying the complete package once; keep account/settings files.
- Board simulation through `XT_BOARD` / `board-sim.txt`, bounded fault/delay/mapped-memory controls and durable output/font checkpoints for isolated qualification.
- Fixed 480p/360p/240p/144p H.264 choices in Settings and the player's Series-style Y Quality menu. During playback, choices follow the video's direct AVC/AAC offers; selection preserves position/pause and warns under sustained pressure without switching source or falling back to a PC. Existing Automatic/720p60/1080p30 profiles retain their adaptive ladder. New messages are available in Portuguese, English, Spanish and Arabic.

### Validated on Xbox — 2026-11-25

- Native 1080p output is sharp with HDMI and 1080p progressive selected in the Xbox dashboard. With the dashboard output at 720p, the app downscales and fast movement can show aliasing. Source quality and display output remain separate choices.
- Account Music, search filters and suggestions, Watch later and resume without an account, Y Quality, the SponsorBlock skip button and Settings were validated with the controller on the owner’s Xbox.

### Fixed

- Video search stays anonymous with a connected TV account, with or without filters and throughout pagination. Catalogue failures retain route, HTTP and numeric API/transport diagnostics without credentials or personal data; HTTP 200 error bodies are rejected.
- Start (☰) prompts on video cards say Save / options in all four languages, with room reserved in the 4:3/large-text footer. Music history uses a clock without a detached arrow; the heart tip is rounded.
- Cropped video quality uses its width class for display (1920×800/24 appears as 1080p24 in the player and Y menu). Source/decode limits, fixed-height matching and recovery still use real dimensions. Account Music shortcuts have local clock/list/heart artwork.
- Xbox MP4 opening and seeks above 2 GiB retain exact 64-bit sizes/offsets by avoiding an unsafe xsdk GCC combine optimization in FFmpeg's demuxer. Large-index and 60 fps/PQ fixtures reproduce the GCC defect in PowerPC emulation; the fix was validated on the owner’s Xbox on 2026-11-25. Opening logs now separate header/seek time and transferred bytes. [Cause and console procedure](bench/opening/README.md).

- Public Xbox packaging rejects benchmark/mute executables even with a stale OFF cache; independent package checks verify production trust in both launcher and app.

- Adaptive recovery uses the measured 1080p30 decoder cost as a floor and preserves higher costs observed in the session. Explicit worker priorities keep UI, PCM and network above video work; SponsorBlock retains its temporary HW5 TLS boost and restores the background priority afterward.
- Video drawing bypasses both UI scale axes, so SD and 1080 output use the whole physical framebuffer while menus retain their scale and margins.
- Cached same-video seeks, including SponsorBlock undo, notify the phone even when the fast reopen never appears as a sampled loading state. Continuous playback keeps its existing notification rate.
- Corona 480i/component simulation selects the kernel SD viewport in both native and safe paths, even when the reported signal is HD. A bounded `board-sim.txt` contract supports board/driver/mode/cable overrides for isolated testing, preserving real hardware detection, viewport and signal timings.
- SD/interlaced dashboard modes use the kernel's existing framebuffer dimensions consistently across display surfaces, swapchain and presentation. 480i/576i/480p preserve the dashboard scaler/signal and use its 4:3/widescreen aspect, including non-square PAL pixels. Boot logs include mode, connector and actual viewport.
- Quality recovery projects the next format from measured decode milliseconds per frame, exact pixels and frame rate. Failed source/cadence steps stay remembered across seeks in the playback session, with increasing retry delays; transient network recovery remains possible.
- Corona/Winchester keep the native video path by default, preserving the tested 360 E baseline; other/unknown board families use the conservative framebuffer/staging path. `video-driver.txt` can explicitly select `safe`, `native` or `auto`. Board/path details appear in both durable boot logs and the normal app/UDP log.
- VOD quality decisions ignore startup and post-switch settling, then require sustained measured overload before descending one rung. A viable 720p30 stream stays at 720p; when no separate 720p30 source exists, 720p60 first tries 30 fps presentation before a lower resolution. Stable measured headroom still restores quality.
- Safe-mode output changes keep the existing display/framebuffer. Font/output resource replacements check GPU idle, reset completed command references and publish a new atlas before retiring the old one; language and fit changes do not recreate the display.
- Native GPU/display setup records checkpoints before register access, including LUT/scaler/surface/line-counter steps. Initial display-show failures free buffers and return an error before interrupt registration.
- Native startup records durable CRT, storage, video/GPU, font, memory, network and TLS checkpoints beside each XEX. First-frame acquire failures are reported instead of accepting an invalid buffer. See `docs/STARTUP-DIAGNOSTICS.md` for interpreting a freeze.
- Startup no longer requires DbgPrint, and the measured kernel exception handler is opt-in. Unsupported XNet limits/socket options can use standard defaults; access-denied errors and TLS validation remain enforced. ABadAvatar compatibility is untested.
- Without `server.txt`, default Automatic mode and settings toggles keep the server disabled. Home shows the native failure and console clock for certificate dates; server recovery instructions and the configured endpoint appear only when the server is effectively enabled.
- Public browsing distinguishes certificate date errors (with the console clock), other TLS failures, DNS, network loss and YouTube refusal in English, Portuguese, Spanish and Arabic. TLS verification remains enabled.
- Startup failures show the reason and recovery steps with a built-in font, persist `startup.log`, and wait for B. The launcher checks four Inter fonts (Arabic fonts load on demand) before handoff and reports launch failures/timeouts.
- Direct VOD playback can recover higher source quality after sustained measured decoder/network headroom, with cooldown and backoff after unsuccessful upgrades. The original profile ceiling survives cached seeks.

### Changed

- Update rules and signed app candidates try `revive360/tube360` first and `PedroHenrique0713/tube360` as a reserve. Both exact repository paths remain allowed through HTTPS redirects, with Ed25519 verification and SHA-256 unchanged. Older public apps need a complete manual package upgrade; see [repository transfer compatibility](docs/REPOSITORY-TRANSFER.md).

- Hold LT/RT to rewind/fast-forward with an accelerating destination preview; release seeks once and preserves pause. Speaker synchronization remains in Settings.

- SponsorBlock with Off, Skip button (default), and automatic skipping; Y skips or returns after an automatic skip, with community warning and attribution in English, Portuguese, Spanish and Arabic.
- Discreet timeline marks, private four-character SHA-256 prefix requests, background loading and bounded per-video session cache. Sponsors, self-promotion and subscription reminders are enabled; intros/outros are preserved.

- Music now tries the TV music catalogue with the existing account grant after a web Music refusal, exposes recent plays/playlists/likes, labels public fallback, and keeps continuation tokens with their original client. Account Music was validated on the owner’s Xbox on 2026-11-25; Music/TV recommendation parity is not guaranteed.

- Arabic interface, native YouTube locale and controller search keyboard (RB switches to Latin).
- Arabic titles in every UI language: contextual forms, lam-alef, bidi and per-character Noto Sans Arabic fallback loaded on demand.
- Full app packages now include four Noto fonts/OFL and FriBidi LGPL notices; copy the complete folder once.

### Known limits

- Fat board families still have no physical acceptance test; simulation does not establish hardware compatibility.
- Arabic still needs native-speaker review.

## [0.3.1] — 2026-11-24

### Fixed

- Videos open again when Google flags your IP for unusual traffic: the watch page redirects to `google.com/sorry`, so the visitor session and the player script now come from routes outside that check.
- Estimated dislike counts load: the public Return YouTube Dislike endpoint refused the app's generic agent with HTTP 403.
- The phone's cast list shows the app's own name (Tube360, or the name in `marca.txt`) instead of a fixed "YouTube 360".

### Known

- Phone casting works with the TV code from the Phone panel; the console is not yet listed by itself in the phone's cast list.

## [0.3.0] — 2026-11-24

Prepared against the last public release baseline, `89a7158` (`git log 89a7158..HEAD`).

### Added

- Comments with controller scrolling/pagination and labeled Return YouTube Dislike estimates.
- Eight playback speeds from 0.25× to 2× with pitch preservation, TV sound at changed speed, and repeat-video with native timer priority.
- 4:3 / 480 CRT layout with safe margins, fit/fill picture modes, large text in SD/HD, and Spanish alongside English/Portuguese.
- Signed Ed25519 YouTube rule updates with compatibility rollback: when YouTube changes something, the console picks up the fix without a new version. In-app replacement of the app itself is held back to v0.3.1 (its launcher froze on a real console in testing).

- Console-only YouTube over HTTPS, with native H.264/AAC playback and no PC requests when `server.txt` is absent.
- TV-code account sign-in stored on the console, recommendations, subscriptions, library, Watch later,
  history/resume, ratings, channel actions and account playlists.
- Native channel and Music browsing: Explore/charts, mixes, search, albums/artists, radio, audio-only queues,
  Now playing, optional lyrics and transitions between audio and video.
- Native phone receiver with SSDP/DIAL discovery, YouTube lounge TV-code pairing, playback queues,
  seek, volume and mute; account, Music and timer priorities survive phone commands.
- Direct Google Cast v2 control from the console, selected audio sent to the speaker, speaker-clock video,
  ownership handoff with an optional server and a saved pending STOP journal.
- Sleep timer runs on the console: 15 min to 2 h or end of video, 60 s warning with volume fade, then the Xbox powers off. No PC needed.
- Members-only badges in home/search/channel grids, explicit access notices and account-backed playback for eligible channel members. Paid access is not bypassed.
- VOD captions, track/language selection, chapters and player metadata.
- Automatic / 720p60 / 1080p30 source profiles, 720p/1080p output selection and original/dubbed audio choices.
  Original audio is preferred over automatic dubbing, including on Nest and in server reserve streams.

### Changed

- H.264 is the primary playback path. The PC is an optional reserve, with original AVC/AAC remuxing when
  possible and MPEG-1/MP2 conversion retained for compatibility.
- Direct playback retries fresh connections, resumes byte ranges and negotiates lighter native sources before
  server reserve; pressure can reduce presentation to 30 fps without restarting the audio clock.
- H.264 decoding uses Xenon-safe VMX paths and mapped video surfaces when supported, with a safe copy fallback.
- Native 1080p framebuffer support, filtered downscaling and private build copies of display dependencies.
- Sidebar access across screens, channel banners, round avatars, library artwork, Music shelves and the
  player icon row below the timeline, with direct like/dislike controls and B navigation by focus level.
- Server live starts at the live edge, keeps video/audio aligned and recovers interrupted streams.
- Nest seeks can reuse an active resource; handoffs fence old sessions, wait for confirmed silence and retain
  TV audio in reserve. Brief speaker network interruptions no longer immediately bounce audio to the TV.
- Exit waits up to five seconds for speaker silence; pending stops can recover on the next launch.
- Isolated recorded account/catalog/media fixtures, local TLS Cast receivers and quality/network probes cover
  the combined native and reserve paths without production accounts or devices.
- Bilingual console-first installation and troubleshooting, versioned allowlist packaging and release/privacy notes.

### Known limits


- HD source profiles do not guarantee sustained 60 fps or 1080p on every console/video/network. Hardware
  acceptance includes actual source, presented rate, audio continuity and both output sizes.
- Direct live Nest audio and live captions still need a common verified clock; live currently uses TV audio.
- YouTube may reject unofficial clients or TV grants; Music can fall back to public browsing.
- Direct audio may continue on an unreachable speaker after a forced app exit. Leave playback with B first.

[0.3.0]: https://github.com/revive360/tube360/compare/89a7158...v0.3.0
