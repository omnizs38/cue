# Changelog

## 1.5 — December 2026

- **the timeline with music's list open, subtitles online turned on, what a downloaded subtitle can be, and Cue.exe telling what it is** (12/12, the author's video and his list before publishing): (1) with the list open beside the cover (or in the mini player), a click on the timeline began a scrub whose release went to the list: the timeline took no click and its dot followed the bare mouse after previous, next, N or a row; the release is the list's only when the press was, and a lost release is noticed on every path that moves a held control (`list_scrub_test`); (2) "auto" turned on in the online page, with an episode open, did nothing until the episode was opened again (the page's own look had marked it looked); it now does at once what opening the film would, once, never over a subtitle already chosen, and turning it off takes nothing off (`online_auto_now_test`); (3) a downloaded subtitle is refused by its first bytes when they are a program's, an archive's or a document's, its name and folder are checked before it is written (one of the four formats, no program's part, no reserved Windows name, no stream, no link on the way), and what Cue wrote again must still be a subtitle (`sub_download_safety_test`, docs/SECURITY.md); (4) the PE's delay-import directory names the seven delay-loaded DLLs (GNU ld left it empty, the look of a program hiding what it calls: 9 of 68 antiviruses on a test build), both manifests say `asInvoker`, and the details name the author, the license and the source (`delay_directory_test.py`, `pe_identity_test.py`); (5) music's list draws again only when it changes (over the bar at 4K: 1.06 → 0.23 ms a frame, the same pixels); (6) `build.bat` builds each folder apart (two `sub_sync.cpp`) with the Makefile's delay-loaded DLLs; the Windows tests are 15 (`state_limits` for its Windows half)
- **contributed: the phone's caches, updates that cannot be checked, the MSVC build ([#29](https://github.com/tinypeep/cue/pull/29), omnizs38)**: the phone remote's picture cache forgets the least recently used picture, not the oldest made; whether a folder looks like a series is read once a session instead of on every listing (a dozen folder reads each time the phone opened a folder; `src/core/remote_cache.h`); a release whose installer has no `sha256:` digest opens its page, as one without the author's signature does (1.5 needs both; the download stopped at once with no way forward); `build.bat` builds and ships libfvad as the Makefile does (the MSVC route had no speech detector to link); `tools/test.sh` gives each test ten minutes and names the one that hangs; a `state.json` held with no sharing is tested to load once the holder lets go (Windows). Not taken for 1.5: the single `stage` target, the Makefile having moved too far since 1.4.2. `contributed_pr29_test`.
- **five things from the author's test of 11/12** (12/12, the installed 1.5 on his PC): (1) the timeline let go when the file goes under a held button: a click at 95% of a song ended it while the button was down, the release went to the engine's window that was leaving, and the next song (which keeps the interface) found the timeline still held, every move of the mouse seeking it (`drop_gesture`; a release lost any other way is noticed on the next move, `release_lost`); (2) with shuffle on, the list's "next" is decided once and N, the end of a song and the phone play that one (`queue_next_chosen`), and the deck sees every change of song; (3) "movimento suave", the music's look, black and white, the cover's tilt and the chapters show over the home as saved from the start (they were copied when a file opened: "desligado" until then); (4) the back arrow under a resting pointer stays, so the first click acts (`rehover`, as the bar's buttons since 16/11), and a right click on the picture with another menu open opens the picture's menu; (5) "salvar quadro" in Portuguese, the home's folder window named "escolher pasta", German's "intelligent" and "Über". `held_gesture_test`, `next_pick_test`, `words_fix_test`.
- **eight things from the author's long test of every function** (11/12, the installed 1.5 on his PC; his choice of the small ones): (1) "sincronia automática": kept still under the pointer for a moment, then back as it was at his choice (the menu grew down over the bar's buttons; it grows upwards again, the switch going up a line with the delay's row); (2) the window's own buttons act at the first click with a menu open (with music's list open, maximize only closed the list; the list now stays); (3) a subtitle file loaded again, by the menu or dragged in, is chosen instead of added once more (the menu listed "pt-BR.srt 1" and "pt-BR.srt 2"), as an audio file already was; (4) "+ pasta" brings only the files the list does not hold yet (the folder's songs already listed came twice); (5) a double click for full screen on a paused film ends on the frame it started on (the first click played it a frame or two); (6) the chapter's note leaves with any other jump (after Shift+→ it still said "capítulo 1 · Abertura" over the end of the film); (7) the file dialogs say "carregar legenda" and "carregar áudio", as the menu (7 languages); (8) two files that differ only in their extension (film.mkv, film.mp4) say it in the list and the home ("film · mkv"), every other name still without one; (9) "smart" in Portuguese is "inteligente", as in Spanish; and, seen checking them on his PC, (10) the delay's row comes in whole when "sincronia automática" is turned off on a paused film (its coming in counted from the last frame drawn, seconds old: it came in at no height and stayed so until the menu was opened again). The credits and licences stay in their own language (legal texts are not translated)
- **a chapter's time in the list, and the subtitle's delay without a subtitle** (11/12, the author's deep test of the other functions on the installed 1.5): the engine moves a Matroska file's chapters by its first frame's delay (a chapter at 4 s came as 3.979 s), and the chapters' list said 0:03 where a click took the film to the frame at 0:04 and the bar said 00:04; a chapter less than a tenth of a second before a whole second is now that second (`chapters_test`). Z and X over a film with no subtitle on moved a delay for nothing and said "sub +0,1 s": they now say "nenhuma legenda" and change nothing (a return to zero still goes through). And the delay's notice says "legenda +0,1 s" in Portuguese, as "legenda ligada" does (it said "sub").
- **music's list stays open for shuffle and repeat** (11/12, the author's deep test of repeat and shuffle on the installed 1.5): with music's list open, shuffle and repeat clicked on the bar closed it, though they are what changes its "next" (previous, next and play already left it open); another button of the bar still closes it. `song_change_bar_test`.
- **four things from the author's deep test** (10/12, the installed 1.5 and the test build on his 4K at 175%): (1) back home from full screen by the arrow, Settings over the home kept the full screen's scale (its rows bigger than in the same window opened any other way) until the window changed size: the home's arrival lays everything out again, and the player's view over the home takes the home's own scale (`App::view_scale`; a song last played also lent it music's raised scales); (2) "sempre no topo" in the Ctrl+T notice and "sempre visível" in the shortcuts sheet: one name, "sempre visível" (as Windows says it; Spanish and Japanese had the same two names); (3) the controls' background switched from "interface": the bar became a pill in the middle and the menu went with it, the switch out from under the pointer; the menu holds its place now until it closes or the window changes size (`settings_pages_test`); (4) the phone remote's page (the QR code) and the news are layers over the window, drawn to its very corners: the window looked square while they were open; their corners follow Windows 11's rounding now (`corner_mask_test`)
- **"next" on the song next really plays, and no dash left in a title** (10/12, found testing the installed 1.5 on the author's PC): with shuffle on, the list said "próximo" on the row under the playing one while N played another song (shuffle's pick); the PC's list (the big window's, the Compacto's) and the phone's now mark the song the app will play next (`PlayInput::queue_next_id`, the state's `nextId`), shuffle's pick or, at the end of a list on repeat, the first one. And a name like "Hunnygloss - Crimson - (320 Kbps)" read "Crimson -" in the card's and the tall window's lists: the dash before a label goes with the label now. `queue_view_test`, `mini_card_test`, `series_identity_test`
- **the bar back in its place after the list, in a wide, low song window** (10/12, found testing the installed 1.5 on the author's 4K at 175%, a song window 2571 x 1108): the list opened from the right click (that composition has no list button) and closed again, the controls stayed where the list had put them, over the cover, the words alone on the right; while the list was open the bar stayed in the column beside the cover, running past the window's right edge. Opening and closing the list laid the controls out again without sending the bar to its new place (the glide follows a frame change, not a panel's); now it does (`relayout_card_dock`). Present since the small windows' compositions (15/11), not from the mini players' changes. `music_small_test` (5 windows, fails without the fix)
- **the mini players as 1.4.2 had them** (10/12, the author, before publishing: "a UI do miniplayer tá minúscula", then "eu gostava do jeito que estava na 1.4.2 o miniplayer", his choices item by item on previews drawn by Cue): 1.5's whole pixels had taken the mini players from 2.5 to 2 at 150% and 175% (his 4K: everything in them a fifth smaller, lost in the same window). They take 1.4.2's pixel again (`mini_scale`: the screen's base on half steps, 1.5 at 100%, 2 at 125%, 2.5 at 150% and 175%, 3 at 200%; the small size a step under, as before); the film's, at his 4K, is 1.4.2's pixel for pixel, the frame over the timeline included. The song's: 1.4.2's controls, sizes and places (previous · play · next, the timeline and its time, the volume and "..." on the column's ends, on the cover's foot; with the list open the playback steps into the foot's row), the title and the artist as 1.5 drew them, centred in the room over the playback with at least 12 art px of air (they were pressed onto it); its window holds the same composition on every screen (336 art px across: `mini_card_long`; 504 px at 100%, 672 at 125%, 840 at 150% and 175%, 1008 at 200%; it was 480 DIPs, too short at 125% and 150% for the words and three rows), where it is still too short the album's line goes before the title steps down; its "..." menu at its own pixel, as the film's (at 1.5's smaller pixel it was "minúsculo"); its title a half pixel under twice the type (his: "o título tá gigante, dá pra reduzir uns 5~7%?": 10% at 2.5, the smallest step on the art grid). In the film's mini player at 3 art px (200%) the 15-second arrows came out as large as play: a step smaller now, as at 2 (`mini_skip_cell`). `mini_card_test`, `whole_pixel_test` (1.4.2's pixels on five screens), `menu_fit_test`, `bar_place_test`, `small_size_test`'s fingerprint
- **music's list fades at its top too** (10/12, the author): as the list goes down, the songs above go out in the same 18 art px fade as at its foot, growing with what is hidden on each side (the foot's was all or nothing). `queue_view_test`
- **the QA before release** (9/12, the author's decisions item by item; every text the interface draws measured against its layer and the others, in the 8 languages, the 4 sizes, his 4K at 175% and Full HD at 125%, every window of `tools/scale_screens.h`: about 20 000 screens, compared with teste-38):
  - **the subtitle switch is the person's choice** (his A): S, the menu's switch and the phone's, on or off, now count as a row of the menu does, for the film and the next episodes of its series (`track_lang::switch_turn`, `series_sub`, `Store::series_sub_none`). S had hidden a subtitle and the queue's next episode came with it again; S turned on over a "none" chosen in the menu was forgotten at the next opening. S now follows the switch as the menu shows it (with "none" chosen it took two presses to turn them on). `track_choice_test` (a night of episodes), `qa_fixes_test`
  - **words cut**: the English news' first title ("subtitles on their own"; it was cut as "subtitles that arrive by themsel…" at Full HD 125% and 4K small); the empty queue's add buttons in German and Japanese ("+ Da…", "+ Or…": the clear button, whose place is kept, says "leeren" and "消去")
  - **track names with the dashes and dots release groups write** ("English – Signs & Songs", "Français — Forcés", "Polski · napisy", "- English -"): read as the plain hyphen, the language said again at the end dropped, "forcés", "forzados" and "erzwungen" read as forced
  - **cue.log says which Cue started**: "start 1.5 (Cue.exe in Cue, github edition)", the .exe and its folder's name only (never the path, never the account's name: `log_where.h`); a second Cue handing its file to the one already open says so before it closes (it closed without a word), and the one already open writes the lines it was keeping first, so that line comes after them (it came above lines written before it)
  - **never a division by zero in the drawing**: 12 places divided by the art pixel rounded down, 0 at a scale under 1 (the fuzzer's 1 x 1 window in the mini player; never one of Cue's windows); `div_px`
  - **the shortcut sheet where it does not fit** (his A): in a song's strip at its lowest (96 px high at 100%) the sheet ran off the window's foot; there "?" says "aumente a janela para ver os atalhos" (8 languages) instead. `shortcuts_test` now opens the sheet in the real windows (a film's on six screens, a song's seven, every size and language) and asserts (it printed 8 "FAIL" lines and passed)
  - **14 subtitles at "maior" in a film's window on Full HD**: the menu stays above the bar while two rows fit there, and scrolls, as the online menu does (it covered the bar and its own CC button)
  - **Settings in full screen at "maior"**: they move right, clear of the back arrow (the margin gives way first)
  - **an online version picked again** while it is on is the person's choice at once (no engine answer comes to say so), and the subtitle files loaded by hand belong to one film (the list was never emptied)
  - **1.4.2's "alang"**: the audio language for every file was still read at the first opening after updating, for a song with several audio tracks; gone, with "slang"
  - **letters no font of Cue had** (his A): Latin Extended-A's 67 missing letters drawn in the Omni's grammar from its own letter and a mark Cue already draws (the caron of č, the degree sign's ring, the cedilla of ç, the acute of ó; the ogonek, the stroke of ł and the double acute drawn in the same way), and 8 capitals of the fallback whose caron or acute was one dot ("Čeština" read "Ċeština"). "Lietuvių", "Latviešu", "Slovenščina" (it read "Slovenčina", Slovak's name), "Dvořák", "niesłyszących" whole. `tools/gen_latin_glyphs.py`, `src/ui/latin_glyphs.inc`, `glyph_latin_test` (and `tools/test.sh` checks the table is the generator's)
  - **cleaning**: 12 unused strings, 11 unused members, the scene grid that nothing filled (`scene_contrast`), `CoverTurnWindow::go`, the queue's pair of 1/12 (`kFolderNext`), 17/11's `LightBreath` (and its benchmark), the global `slang`/`alang`, comments that said otherwise than the code, two tools that no longer built and eleven previews of decisions already applied (`tools/long_session.cpp` builds again), and the Windows build's five warnings
  - **updating from 1.4.2, proved**: the 1.4.2 updater's own code reads the 1.5 release (its installer, size and GitHub's SHA-256; the `.sig` beside it is no installer to it); under Wine, the published Cue 1.4.2, installed, found 1.5 on a local stand-in for GitHub, downloaded and checked it, and the 1.5 installer installed over it and opened 1.5 with the settings, the recents and the data folder as they were; then a test 1.5 with test keys took a 1.5.1 signed with them (from the notice to Cue open again in 1.5.1, the settings kept), opened the release's page for one without a signature (nothing downloaded) and refused one signed with another key (downloaded, refused, deleted, the release's page). That run found a bug: a wrongly signed update said "couldn't download" and kept offering it, instead of opening the page (Cue looked for "signature" at the start of an error that starts with "download: "; now the updater says so itself, `UpdateMsg::not_signed`). The uninstaller, silent, removes the folder, the shortcuts and the entry in Windows' list. `tools/sign_update_win.cpp` (`make sign-tool`): the author signs an update with a double click, no Python
  - **the tests that only run on Windows**: `audio_engine_test` still expected the music scene 1024 wide (it is 1920 since 1.4.2) and failed on any PC; all 14 pass under Wine with media made by `tools/make_test_media.py`
- **the song's mini player, laid out again** (9/12, the author: "pq o nome da musica ta minusculo no miniplayer?" and "parece que o espaçamento n ta fazendo mt sentido"; his choice B of three, drawn by Cue): beside the cover one block centred on its height, the title, the artist and the album's list, the timeline, then one row with the volume, previous · play · next and "..." (the words were held to the cover's top and the controls to its foot, with whatever was over left between them, the words centred and the volume and "..." on the column's ends, three rows of controls); the same air left of the cover, between it and the words and right of them (33, 49 and 50 px on a 4K screen at 175%); the title at twice the type when the column holds it, as in the large window (it stopped at one and a half in the card); the block laid out on the words as drawn, and again when they change height, the controls gliding there; with the album's list open the controls step down to the cover's foot, as before (`tests/mini_card_test.cpp`: 120 windows, 5 screens, 4 sizes, a short and a long title)
- **the sound and the subtitle a film opens with, in the person's language, reliably** (9/12, the author: "o Cue está colocando minhas legendas em espanhol"). The cause, from his cue.log and state.json: any track the engine reported as on more than a second after the opening counted as a choice by hand, and its language became the one for every film after it. The sync's corrected copy did it (proved on 7/12: four Adults episodes opened on Cue's own track 6, and state.json said the person had chosen track 8, the sync's copy), and so did the subtitle taken again after a sound change, the S key's first track and Cue's own return to an online version. On 8/12 European Spanish became the language of every film that way; on 9/12 Undertone and Mother Mary opened in Spanish. Now:
  - only what the person does is a choice (a row in the menu, the phone, a file loaded, dragged in or picked online), and it stays with that film and the next episodes of its series (`Store::series_langs`), never with every film (`slang`/`alang` are no longer used or written);
  - the sound: a Portuguese dub first when the film has one (the person's language: Cue's, then Windows' region), else the file's default; never a commentary; Portugal's Portuguese is another language to someone in Brazil (his choice);
  - the subtitle: heard in the person's language, only a forced track; otherwise theirs (their region's first, plain before SDH), then English, then the file's default, else none (it took the list's first track, any language);
  - a track's language is read in its tag, its title ("Português (Brasil)", "Brazilian", "PT-BR"), a file's name beside the film ("filme.portugues.srt", "filme.pt.forced.srt", "filme.pt-BR.hi.srt"; the engine took "cue" and "hi" for languages) and, when they are missing or disagree, its words (`text_lang.h`: offline, the first 16 KB, about 1 ms, on another thread after the picture is up; a film's own track through its index, 60 lines, `subref::first_words`); what the words said is kept for the file;
  - a remembered subtitle that is not there (a sync copy's number from another opening) no longer leaves the engine's own pick: Cue chooses; a copy is remembered as the track it stands for;
  - turning subtitles on (S, the menu's switch, the phone) takes the person's language, not the list's first track;
  - the menu names a region once and in words, only where it tells two tracks apart (also when only one of them says it: "Français (Canada)" and "Français", not "Français 1" and "Français 2") or it is the person's language from another country: "Français (CA) (Canada)" is "Français (Canada)", "Español (419) · Latin American" "Español (Latinoamérica)", "chinês (HANT) · Traditional" "chinês tradicional" (`tests/track_choice_test.cpp`: 25 real films' tracks, his own included)
- **the small size, always a step under the standard** (9/12, the author on teste-36: "acho q o pequeno nao ta fazendo mt sentido"; his choice "A" with a floor): it had rules of its own and came out equal to the standard in some windows, two steps under it in others (on his 4K at 175% the film's window, the bigger one, had a smaller bar than half the screen). Now it is the standard size a step down in every window and in all that is drawn there (the bar, the home, the menus, music, the mini players): 4 is 3, 3 is 2, 2 is 1.5, never under 1.5; where the standard is 1.5 the small size is the same (`small_of` in `ui_scale.h`). Taken from the standard, it keeps all its coherence (it only grows with the window, a window inside another never has the bigger bar). The standard, large and larger sizes do not change in any window (`small_size_test`: a fingerprint of 182,178 sizes taken before). On his 4K: half the screen and a third 2 (were 3), the smallest window, the mini players and music's small windows 1.5 (were 2), the rest as before; Full HD at 125%: nothing changes. The home's Settings at the small size may take that size's own pixel before it turns into a column (`home_floor_scale`)
- **the bar only grows as the window grows, the small size never tiny, menus that follow the bar** (9/12, a fine-tooth pass with the author's 4K at 175% in teste-35 as the reference, 26 screens, every Windows 11 snap layout, drags edge by edge; his "ok, pode seguir" for items 1, 2 (option C) and 3; item 4, a quarter of a small screen, kept):
  - **one staircase** (item 1): the film's bar went back and forth while the width changed (on his 4K at the standard size: 1000 px 3, 1280 px 4, 1600 px 3, 2200 px 4; 338 steps back in the width sweeps, 132 in proportion), from three raises (a tall window, an almost square one, one on its side), each rounded its own way, and the snap layout "one third" (1280 x 2076) had a bigger bar than half the screen. Now `film_bar_scale` (`src/core/ui_scale.h`) takes, for the window's height, the sizes from the narrowest window to the monitor's whole width and smooths them into a staircase that only climbs (the nearest one to each window; a tie goes down). On his 4K every window he saw stays the same; "one third" is 3, as half the screen; Full HD at 100, 125 and 150% the same. Kept per height, so an edge dragged sideways reads it again (0.0005 ms); a new height redoes it (0.19 ms on 4K)
  - **the small size never at 1 art px where the standard has 2 or more** (item 2, option C): words 7 px high in 34 windows (Full HD at 100% beside another window, 1280 x 720); now 1.5, the whole interface, as the base already was
  - **an open menu redoes itself with the bar** (item 3): "..." open while the bar folds or unfolds gets the buttons it just took or gave back (they appeared only when opened again); a menu whose button went into "..." hangs from "..." and goes back over its button when it returns (it stayed on "...", 12 to 24 px off: audio, account, online). 77 928 steps in 8 screens: 8 664 differences from opening it there, now 73, all inside the bar's own anti-flicker band
  `scale_coherence_test` grew: the snap layouts (a quarter, a third, two thirds) in the windows checked one inside another, 936 drags (width, height, proportion) with no step back, the small size never 1 beside a standard 2, menus after two drags equal to opening them there, "one third" on his 4K at 3; `ui_scale_test` (option C)
- **the bar's size coherent from one window to the next** (9/12, the author on the teste-34: "ficou PÉSSIMA ... gigante", the half window's bar at 4, across 80% of the width; "não parece que a interface e a escala acompanham"; and "uma análise bem completa, também em outras resoluções, como 1080 por 1920"): where Cue raises the bar above the window's own size (half the screen, a phone, square or 4:5 video, music framed close or small), a half step now goes down, never up (the raise already made it bigger); a raised bar never goes past the bar of a window that is only wider (`wide_twin_scale`); music's larger words on a half step go down too. On his 4K at 175%: half the screen at the standard size 3 (4 in teste-34, 3.5 before whole px), as at the small size; maximized 4 and 3; a phone video's at the small size 2. The list of screens grew to 26 (monitors on end 1080 x 1920, 1440 x 2560 and 2160 x 3840; ultrawides 2560 x 1080 and 3440 x 1440; 1920 x 1200; 2560 x 1440 at 125%; 4K at 125 and 200%; 5K; a 3:2 tablet), with a monitor on end's top half among the windows: every menu fits on all of them (`screen_sizes_test`, 13992 menus). A window that fits inside another never has the bigger bar at the small and standard sizes: 39 such cases before whole px (his 4K among them: the small size's bar bigger beside another window than maximized), 1 now, known (`scale_coherence_test`). And on a monitor on end a film opens across 90% of its width (two thirds of 1080 px left a 723 x 407 window, its bar a fifth of the height)
- **the login leaves no copy of the password or the session behind** (8/12, a review of the login's security before release, the author's yes): every copy of the password and of the session's token was already wiped once used, but a few were left in freed memory by buffers that grew (the field as it was typed in, Backspace, the eye's view, the request's body, the headers, the answer as it was read and parsed). Now none: room taken once, nothing grows, the token moved and never copied. Only someone who can already read Cue's memory could have read them (the same Windows user, who can read the session in the Credential Manager anyway): tidiness, not a hole. Checked by `account_view_test`, `sub_account_test` and `account_secrets_test`
- **whole art pixels at the small and standard sizes** (8/12, the author: "a melhor UI/UX possível, qualidade Apple", and his yes): at 2.5 or 3.5 art px the pixel font's strokes alternated 2 and 3 px (or 3 and 4), the letters uneven side by side, in 16 of the windows on the list of screens (his 4K at 175%: beside another window, the welcome and the news at 3.5; the mini player and the smallest window at 2.5). From 2 up, the small and the standard sizes are whole: a half step goes to the whole neighbour whose bar (about 41 art px) takes nearer 8% of the window's height, the share it has on his 4K, the larger one only where there is room (`art_settle`, `ui_scale.h`); a window wider than 16:9 gets the controls of the 16:9 one of its width. The same in a phone video's and a square video's bar (at most the steps up they had), music's framings, the mini players, the menus that step down to fit a small window, music's lists and its larger words (the title, the artist), the welcome (and its four sizes' examples) and the news. "grande" and "maior" keep their half steps (whole, "maior" took a quarter of a notebook's film window). The smallest window is as small as before (800 x 450 px at 175%: `ui_window_base_scale`), at 2 inside. Changes, screen by screen: 34 of 420 (screen, window, size); his 4K: beside another window 3.5 -> 4, the smallest window and the mini player 2.5 -> 2; Full HD at 100, 125 and 150% unchanged (`whole_pixel_test`; `screen_sizes_test`, `ui_scale_test`, `portrait_bar_size_test` and `bar_place_test` updated to the rule)
- **the review before release** (8/12, the author's "todos"; every screen drawn by the interface's own code at the author's 4K at 175% and Full HD at 125%, in its windows and the 8 languages): a screen's shape in a name ("4x5", "9x16", "1x1", "16x9") is no longer an episode, nor is "1 e 2" episode 2 (the author's clip was "S04E05", and a folder of a post's formats played on by itself; sizes and shapes are part of a name, not the number a series counts by); the shortcut sheet ("?", which brings the bar up) fits above the bar and under the window's buttons, no bar button's name is drawn over an open menu, and in a song it lists only a song's keys; the queue's title stays whole (the auto-play switch takes its short name, "auto", where its full one pushed the title off: Spanish, French); a notice wide enough to reach the window's buttons or the back arrow goes under them; the up-next notice is sized in the window's own pixel (at 1.5 and 3.5 it was narrower, the name cut early, the x off its box) and says "a seguir" in lowercase like the rest of Cue; in full screen a right click by the back arrow opens the menu under it; a video with no sound says "sem som" on its card; a subtitle's title that names its language says it once ("English · SDH", "Português (Brazil)"); the account's message ends where the rows' words end; the phone shows a film's name as the home does ("Severance · S02E03"); the news name the auto-play switch as the queue does; German's picture page with its nouns capitalized; a notice with a name longer than the window (no spaces to wrap at) gives way in its middle instead of running past both edges (a vertical video's window on 1280 x 800 and 1366 x 768). `release_review_test`, `remote_test`, `logic_test`, `media_info_test`.
- **the subtitle sync leaves nothing behind** (8/12, the author's yes): a film or Cue closed while the sync listened left the helper's samples (`sub-sync.tmp.a.pcm`, `.b.pcm`, about 200 kB) in Cue's folder, as the helper was ended before it could delete them. Cue's tidy at start (on its own thread at the lowest priority, once, after the corrected copies' rotation) now deletes them and a half-written answer (`.part`), and never while a helper works, this Cue's or another's: the helper holds a lock named for the Windows session from before its first file to after its last, and the tidy goes ahead only when the lock is free, without waiting (`src/win/sub_sync_scratch.h`). A helper that starts meanwhile waits the few milliseconds the deletion takes (60 s at most, then nothing is touched and the sync is tried again later). Only those names: never the app's answer, a corrected copy or anything else. `sub_sync_cache_test`, `sub_sync_scratch_win_test` (Windows: a helper at work keeps its files, one ended in the middle has them cleared, nothing else touched).
- **downloaded subtitles kept in Cue's folder, the file page as a card, a feed video's bar a size up** (8/12, the author): the subtitles Cue downloads go to `%APPDATA%\tinypeep\Cue\subtitles\<name>\<size>\`, never beside the film (the person's folders get nothing from Cue; a subtitle dragged in or already beside the film stays where it is); at each opening the engine is told that film's folder as one more place to look (`sub-file-paths`, appended as one path), so it comes in as one beside the film would. The name's folder (16 hex digits of the file's name) finds it again after the film is moved; the size's keeps another film of the same name from getting it; the film's size is read only when its name has a folder there, on a worker, within 150 ms. The folder stays under 32 MB and 400 films, the oldest first, only Cue's own names and subtitle files touched (`src/core/sub_store.h`, `sub_store_test`, `tools/kept_subs_engine.cpp` through the real engine). The "about the file" page: the name without its extension, small caps with what matters at a glance (4K, HDR, 24 fps, stereo, 5.1, lossless), then a line each for the picture, the sound, the file and its length, each with its sign, in the words people use (MP4, MKV, HEVC, Dolby Digital Plus); HDR from `video-params/gamma`, asked with the other answers without waiting (`media_info_card`, `media_info_test`). A 4:5 video in a window wide enough for the film's bar gets that bar a size up until it fills a share of the width (at 4K 175%: 3, as a 16:9 film there, it had 2.5; `portrait_bar_size_test`).
- **another film's subtitle, and notices in words** (8/12, the author: "teve uma instância que ele passou a legenda de outro filme"): the sync's corrected copies were numbered in the order of each start's syncs (1, 2, 3, again at every start), so a film synced in a later session wrote over an earlier film's copy of the same number, and that film opened with the other's lines. Each copy now has a name that never repeats (the moment it is written, mixed with the process and the sync's number: 16 hex digits); copies with an old name are not used again (the film is heard once more and gets its own). The notices say what happened in words: "legenda ligada" with the CC sign when a subtitle comes in (dragged in, or found online on its own), "legenda acertada" once when the sync moved a subtitle by a second or more (nothing when it was nearly right: only the CC button's light stops), and none while the subtitle menu is open (it shows it). "CC ✓" is gone
- **no pops with the balanced volume, and no "loading" pointer over a film** (7/12, the author: "uns pop-ins no áudio"): the compressor heard a loud sound only once it played, so its first 20 ms (40 in a song) came out full and then dropped: an explosion 8.9 dB over what followed, a door 4.9, a chorus 10.6 (`tools/medir_estalos.py`). The engine's own compander now looks ahead (the sound waits 12 ms, 20 in a song, while its level is read): 2.1, 1.6 and 1.3 dB, over 0.3 s, never a click; voice and songs at the same level as before, the engine knows of the wait (lips and voice together), music's light waits with it; checked through the real engine in the eight hard cases (on and off 60 times, another output, another track, three tracks together, no sound, paused, a jump right after, a song). A film opened with a double click no longer shows Windows' "working" pointer over the window while the engine loads
- **the phone remote gets subtitles online, full screen, the balanced volume and auto-play** (7/12, the author: "o legendas online era o que eu mais queria colocar no celular"): Subtitles > online, under the subtitle row (also when the film has none): the PC's page, searching when it opens and nothing was looked for yet, the versions (the one on says "em uso"), "buscar de novo" and the credit to OpenSubtitles.com; at the day's limit, "entre com sua conta no pc" (the password never goes through the phone). A full-screen button at the bottom, left of "a seguir"; the balanced volume and auto-play as switches. `remote_online_browser.cjs` and the remote's tests
- **the balanced volume: where it works** (7/12, the author): "smart" (the default: films, never a clip or a song, as before), films and music, films only, music only; the Settings row says the choice in a word with an arrow to its page, a word that never widens a menu (in a narrow window only the arrow), the page says what each one does. 8 languages. `even_volume_test`, `settings_pages_test`
- **the picture: brightness, contrast, intensity and sharpness** (7/12, the author's "pode seguir, capricha no ui/ux e no feeling"): a page in "..." with four rulers that glide, for the film and the next ones from its folder (episode after episode) while Cue is open, a default the person can set ("usar como padrão"), "restaurar padrão" that becomes "desfazer"; a click on a ruler never makes the page vanish, only a drag; the timeline's preview, the room's light and "salvar quadro" show the picture as adjusted; on a PC whose picture is drawn by the processor, sharpness stays still ("só com placa de vídeo"). Through the engine's own controls (`gpu-next`, libplacebo), no shader of Cue's. `picture_adjust_test`, `picture_panel_test`
- **weak PCs** (7/12, the author: "o vídeo responder na hora, abrir rápido"; measured on a processor held to 60, 90 and 120% of a core, slow disks simulated): a film the processor decodes and cannot keep up with fell seconds behind its sound (4K HEVC 10-bit at 90% of a core: 2.1 s on average, 3.8 s at worst); with the sound as the clock and up to 8 threads the decoder now skips the frames nothing else needs (`framedrop=decoder+vo`, `device_tier.h`): 33 ms and 129 ms; where the decoder keeps up nothing changes, and on a strong PC it never comes on. Three waits on the engine gone from everyday paths (the time after a jump: up to 11 ms on the author's PC, 20 on a weak one; the file's 15 details, asked without waiting when the first frame shows; the mini player's frames lost, from the engine's own reports). `usage:` lines say the frames lost; `--weak-pc-test` makes a strong PC behave as a notebook (for `medir-pc-fraco.bat`). `pc_fraco_test`
- **the new tools when things go wrong, and the queue brings the folder's season** (6/12, the author: "funcionem sempre, falhem com uma mensagem clara, nunca travem"; and users: "seria ideal se o player carregasse sozinho o resto dos arquivos da pasta, já em ordem"):
  - **subtitles online**: the search's and the download's steps apart from the network (`src/core/online_flow.h`), tried against a made-up service in every way they can fail (`online_flow_test`). An answer that is not a search's (a page, a cut answer, nothing) is the service breaking, "OpenSubtitles ocupado", no longer "nenhuma encontrada"; a request that got no answer in time (connected, the service silent) is "ocupado", no longer "sem conexão"; each request has a time for the whole of it (30 s on the api, 45 s for the file), so a service answering a byte at a time never holds "procurando…". A film changed, or Cue closing, stops what is not sent yet: a download is never asked for a film no longer playing. The app's key and pacers are never destroyed while a search may still use them. Every failure is in cue.log (not only with `--log`): where ("search by hash", "search by name", "download, the link", "download, the file") and the codes ("http 503", "network 12007"), never a name, a user or a token. A login without an answer in time is "ocupado" too.
  - **a recording made in parts**: OBS and the like often keep everything mixed on the first track and each sound on its own on the others; playing them together doubled every sound. The sound helper (same helper, job and priority as the episodes' sound; one way to start it, `run_sound_helper`) reads 8 s of each track from three places of the recording and tells which ones the first already holds (`src/core/track_mix.h`: the first's projection on each other track is about 1 when it holds it, about 0 when not; lined up within 60 ms). Meanwhile the first plays alone; it holds them all: nothing changes; it does not hold some: those come in with it, as the audio menu would; it could not tell: all together, as before. Only for files on this PC's disks (never only in the cloud, never the network), never over the person's choice, remembered while Cue is open. Checked with the real engine on recordings made like OBS's (`tools/track_mix_engine.sh`). And GitHub #25 again: "obs", "replay" and the like count only as whole words ("The.Lobster.2015" and "Jobs.2013" are films), and a track named for a language ("English", "Português", "Dublado") is a film's. `track_mix_test`, `multitrack_test`.
  - **"volume equilibrado"**: pushed through the real engine (on and off 60 times fast, the sound device reopened, tracks switched between stereo, 5.1 and mono, tracks together, a video without sound, a song: `tools/even_volume_engine.sh`), every case fine; the change now asks the engine for its answer, and a refusal is said in cue.log with its code and the switch's state follows what the engine has.
  - **the subtitle sync**: a subtitle 8 minutes off is found; 12 minutes off (past the 10 it looks in) and another film's subtitle are never put on with a wrong delay; a film silent for its first 20 minutes is found where its lines are (`sub_sync_edges_test`). A helper that broke says its exit code in cue.log.
  - **auto-play**: the next episode that would not open (deleted, broken) is said ("não deu pra abrir ... · pulei") and the one after it plays, as the queue does, instead of the home; cue.log says the engine's code for any file that did not open.
  - **the queue brings the folder's season** (preview `previa-fila-pasta-*.png`): an episode opened from a folder, with no list of the person's own, shows its whole series in order (2 before 10, season by season; the ones before it on top, to go back), each row with its picture, any row playing with a click; still never dragged, removed or cleared. Only this show's videos (`remote::series_files`, the same order "a seguir" walks: compared on 5100 random folders), at most 512 around the playing one, from the folder Cue already reads on a worker (4000 names at most, none opened or brought down from the cloud). `series_files_test`, `folder_queue_test`.

- **signing in shows it, Caps Lock said, the name without "conta:", and 1.5's news** (5/12, the author: "o login não tá funcionando", "não dá a entender que ele tá logando, porque ele apaga a senha", "mostrar que a maiúscula tá ligada", "não precisa estar escrito conta: biel"): after "entrar" both fields stay as they were sent, greyed and locked (the password's field keeps only how many dots were sent; the password itself already went to the login and was wiped), and "entrando…" runs its light like "procurando", until the answer; refused, the password's field empties and has the keyboard again. Caps Lock on: "caps lock ligado" right under the password, with the key's own mark (a new 7x7 icon), read at every key, at the window coming forward and at the start. Signed in: a toast "você entrou como {name}", and the online page's row is the person's mark and name with "sair" at its end ("conta: biel" and its string are gone). The login's answer is always in cue.log now, with the service's code and its time ("subtitles online: account login refused (http 401) in 412 ms"), never a name, password or token. The news screen is 1.5's (`CUE_NEWS_VERSION` "1.5"): subtitles found online (a globe, a film's frame, its lines coming down into it), the balanced volume (a film's loud bars pressed between a ceiling and a floor), the next episode by itself (one ends, the next comes in); 1.4.2's cards and strings are gone. 8 languages. `account_view_test`, `account_secrets_test`, `i18n_layout_test`; `tools/preview_login.cpp`.
- **why a file did not open** (3/12, the same round; waits for the author's yes on the preview, `cue 1.5\previa-mensagens-perf-usab.png`): the home said "couldn't open that" for everything. Now, when it can be told at once without asking a slow disk (`src/core/open_failure.h`): the engine does not know the file (an unknown format, an empty or broken file: "Cue doesn't recognise this file"), the file's drive is not there (a pen drive pulled out, an external disk off: "that file's drive isn't connected"), the file is gone from a local disk ("that file isn't there any more"); the network is never asked, and anything else keeps the old words. 8 languages. And pt-BR in the Cue's own voice everywhere: "não deu pra" (four lines said "não foi possível" or "não deu para"). `open_failure_test`, `tools/preview_mensagens.cpp`.
- **speed and use, measured** (3/12, the author's "desempenho e usabilidade"; nothing on the screen changes): what only the author's PC can tell is said in `cue.log` (`src/win/app_measure.cpp`): the start once (how long Windows took before Cue's code ran, the window drawn, the engine's DLL mapped, the engine ready, how long the PC had been on); each file's jumps when it ends (arrows, clicks and drags: how many, the median and the worst until the new picture, and where the file was: this PC's disk, an external one, the network; `src/core/seek_clock.h`); with `--log`, a line a minute (what Cue was doing, its share of the processor, the decoding, smoothing, the charger or the battery and how much it fell; `src/core/usage_line.h`); a change of screen scale (how long the window took to fit it, how many times it was resized and the interface's size changed); and the online subtitles' look and download, each with its time. Two fixes: a change in Windows' list of sound outputs that leaves the default where it was (a screen's HDMI sound sleeping or waking, another device paired) no longer reopens the film's sound, a short gap (the engine follows a new default by itself; Cue's reopen stays for a real change and a lost output); and a film on a network folder keeps 15 s of what it played behind it (`demuxer-max-back-bytes`, file-local, 12 to 64 MiB by its bitrate; `src/core/back_ring.h`): measured with the engine on a simulated Wi-Fi folder, a 4K HEVC film at 40 Mbit/s decoded by the processor, the left arrow 1387 → 847 ms (median), 2258 → 1542 ms (worst); this PC's disks and external ones gained nothing (the decoding is the wait there) and keep the 12 MiB. Tools: `tools/seek_timing.cpp` (the jumps through the engine with Cue's options, on `tools/slow-disk`), `tools/i18n_screens.cpp` (the menus in the 8 languages on the notebook and Full HD screens: 29 568 menus, none out of place, no word cut). `perf_measure_test`.
- **a screen whose clock runs a film ahead of its sound** (3/12, a report on 1.4.2: a notebook with a 165 Hz screen and an RTX 4060, a 1080 x 1920 film at 30 fps with smoothing on; the picture ran 9 s in 4 s, the engine warned "Audio/Video desynchronisation detected!" and the sound underran; timed by the sound, `video-sync=audio`, the same film played right): while a film is timed by the display it is watched against the wall clock (`src/core/clock_watch.h`: two measures of 2 s in a row 15% or more ahead, never for a film that falls behind, one played faster on purpose, a seek or a pause), and the engine's own desync warning is counted (twice in a file). Either one, and that screen (its name and refresh rate) times every film by the sound until Cue closes, smoothing is not offered there (it needs the display's clock), the picture jumps back to where the sound is, and cue.log says so with the rate the engine read and measured ("display clock: ..."). `clock_watch_test`. Then, after a closer look the same day: the engine on a simulated screen whose presents never wait (a driver's "vertical sync: off" or "fast" in a window, the likeliest cause) does not always run fast; at some present rates it keeps the clock's pace with the picture 0.3 to 0.5 s ahead of the sound, steadily, and never warns. So the gap is watched too (the sound's position against the picture's, twice a second, `audio-pts` asked without waiting): the picture 0.15 s or more ahead for 3 s, after 2 s of steady playing, counts the same; behind never does. The engine's traces of seven such screens and controls are kept in `tests/data/clock/` (`tools/clock_traces.sh`) and replayed by the test: the four bad ones found within 5 s, the three good ones left alone.
- **the interface's size on notebooks and Full HD** (3/12, the author's "tamanho e escala", his 4K at 175% the reference: a film's window at 3 art px, its bar 8.5% of the height; maximized 4, 7.9%): measured first on 15 screens (Full HD at 100, 125 and 150%, notebooks from 1280 x 800 to 2880 x 1800, big monitors), each in its windows (maximized, full screen, snapped to half, the smallest, a film's, a phone video's, the home) at the four sizes (`tools/scale_survey.cpp`, `tools/scale_gallery.cpp` and `tools/scale_sheets.py`: the windows drawn by the interface, a sheet per screen). Then, his choices on the previews:
  - **an ideal exactly between a half and a whole art pixel takes the whole one, from 2 up** (`ui_scale_at`): 2.25 (Full HD at 150% in every window, at 125% maximized and in full screen) was rounded up to 2.5, a half pixel (the pixel font's strokes 2 or 3 px wide) and controls a quarter bigger on the screen than on the 4K; on 2 the bar is 8% of the screen, as there. Bigger screens at 150% follow (2560 x 1440 and 2560 x 1600: a film's window at the 4K's 8.5%), and the smallest window at 150% is 640 x 360 (the same rule). The 4K at 175%: not a pixel changes.
  - **the standard size is never 1.5** (his "B"): the half pixel the font shows most (strokes 1 or 2 px). A window at 100% that had it (Full HD's film window and home, beside another window; 1366 x 768, 1280 x 800, 1440 x 900, 1536 x 864) gets 2, as the maximized window already had, and the larger sizes step up with it (at 1280 x 720: 1, 2, 2.5, 3). Where 2 does not fit (the smallest window, the mini player, a phone video's bar) it stays 1.5.
  - **a phone video on a small notebook** (1366 x 768, 1280 x 800 at 100%: a window about 340 px wide) is never 1 art px (words 7 px high, buttons 16): 1.5 while the dock holds in 92% of the width (`portrait_scale`).
  - kept: in the smallest window the subtitles' style and the list cover the bar's right end (to fit they would be 1 px).
  `screen_sizes_test` (new: 15 screens x 6 windows x 4 sizes, film and song, every menu: 7 920 menus whole in the window, clear of its buttons, the back arrow and the bar, no word cut; and the approved sizes locked), `ui_scale_test`, `portrait_bar_size_test`, `adaptive_bar_test` ("maior" at 100% in a 1000 px window: repeat goes to "...").
- **the subtitle sync at work, seen with its menu closed** (3/12, the author's option 1 of two): after 2 s of listening, the bar's CC button carries the light the menu's "auto" has (with reduced motion, lit and still); a sure answer ends it in "CC ✓", a doubtful one or a stop just ends the light. Measured first: on the author's PC 2.7 to 5 s of listening (his cue.log of 24/11), and here, with the helper's engine and options on a film of 1 h 50 in 1080p, about 3.5 s on an SSD, 10 on a notebook's hard disk, 23 on an external one, 30 on a USB 2 pen drive, 27 over Wi-Fi (`tools/sync_timing.cpp`, with `tools/slow-disk`'s simulated disks). cue.log now always says how long it listened ("sub sync: apply, ..., in 3.4 s"). `sync_sign_test`.
- **stability pass** (3/12, the author's "performance e estabilidade"; nothing on the screen changes): an ASS subtitle whose `Format:` line names fewer than the usual fields (`Format: Start, End, Text`) made the sync read past a line's fields, and its corrected copy write past them (`tools/fuzz_files.cpp` found it at once): the fields are now read by the names the line gives, and one it lacks is not there; the sync's copies' cleanup at the engine's start no longer goes through `std::thread(...).detach()` (1.4.1's rare MinGW crash at a worker's start) and nothing of it can end Cue; the phone's address lookup and the phone scene's sounds cannot end Cue when Windows refuses a thread; the phone remote's loop pauses when accepting keeps failing (it could spin a core); every helper (thumbnails, sync, episodes' sound, shader warm-up) at most 1.5 GB of memory (`JOB_OBJECT_LIMIT_PROCESS_MEMORY`, the author's yes; the self-check reads it back, code 14). Tools: `tools/fuzz_files.cpp` (a song's cover, a film's header and index, the `.ogg` kind, the sync's subtitles and Matroska tracks, `state.json`; real files from ffmpeg when there is one) in `tools/fuzz.sh`; `fuzz_play` now drives the online page, the account's page and its fields; `tools/sanitize.sh` links the sync's detector and skips every Windows-only test (it could not build the sync's tests); `tools/benchmark_online.cpp`, `tools/long_session.cpp` (3 hours of a film, 40 episodes, 6 hours of music: the interface's memory stays flat); `cue-monitor` also watches a test build (`Cue-<x>.exe`). `sub_sync_test`, `hardening_scan_test`.
- **the review's fixes** (2/12 night, the author: "fix every problem"; docs/SECURITY.md): an update Cue cannot check (no `.sig`, or a bad one) opens its release page instead of being installed, so nobody is stranded on an old version; `Cue.exe --self-check` (`TESTAR\conferir-seguranca.bat`) runs on a real Windows what the tests here cannot (the signature through CNG with both author keys, a real helper inside the job, the DLLs from System32, the DLL rule); a second account of the PC installs into its own `%LOCALAPPDATA%\Programs\Cue` instead of being asked for an administrator, and an older C:\Cue of another account is never taken over; an e-mail as the account's name is sent (the username hint comes on the refusal); the service's key is padded in Cue.exe. `hardening_scan_test`, `account_view_test`.
- **teste-9's first look** (the author, 2/12 night; preview `previa-barra-vertical-notebook.png`, `previa-online-e-sobre.png`):
  - **a vertical video's bar on a notebook was tiny**: a small portrait window had a small window scale, and the 15% off took a whole half step from it (1.5 art px at 540 x 960, 125%). It now never goes under the screen's standard size for the chosen size, as long as the compact dock fits its old share of the width (`portrait_scale`'s floor: `ui_base_scale`); bigger windows unchanged. `portrait_bar_size_test`.
  - **About no longer credits OpenSubtitles**: their terms ask for it where subtitles are chosen (the online page) and in the Store's listing; About was an extra (2/12's choice undone).
  - **"entrar com sua conta" always on the online page** (it appeared only once the day's downloads were gone, and the author could not find it); the day's limit is said above it once reached. `account_view_test`.
- **the open questions of 1.5, settled** (the author: "decide for me", 2/12; preview `previa-decisoes-1.5.png`):
  - ~~About credits OpenSubtitles.com too~~ (undone the same night: see above).
  - **"OpenSubtitles ocupado"** when the service asks to wait past the waits (429) or is down (5xx): said as the service's state, no longer as "sem conexão", which stays for no answer at all. On the online page, in the notice and on the account's page. New words in 8 languages (`online.busy`).
  - **an e-mail address as the account's name** is never sent: OpenSubtitles' login takes only the username (their API; people trip on it in other players), so the page says "use o nome de usuário, não o e-mail" and keeps the password for the next try. The field still says "nome de usuário". New words in 8 languages (`account.email`).
  - **the second version, on its own (B2, the proposal of 2/12)**: the sync heard the whole film and is still not sure of the version Cue put on by itself: the next version of the list is fetched, put on and heard again. Once a film; never after the exact version (made for this file), never one the person chose, never with the day's last download; not sure of the second either, back to the first (no new download). Nothing new on the screen. `sub_fetch::second_choice`, `sub_fetch_test`.
  - **the privacy policy**: `PRIVACY.md` (English and Portuguese), linked from both READMEs, for the Store's listing and GitHub; the account, the second version and the update's signature included.
  - kept as they were: the credit's words ("legendas do OpenSubtitles.com", lowercase as the rest of Cue; the Store's listing uses their exact "Subtitles provided by OpenSubtitles.com") and the download's first link only from `www.opensubtitles.com` (the author's "endereços exatos", 30/11: a test with a real account says whether a signed-in download comes from another of their hosts).
- **the PC's own defences** (a review the author asked for, 2/12; docs/SECURITY.md "1.5: the PC's own defences"; nothing on the screen changes): the install folder (`C:\Cue`, or one ending in `\Cue`) gets its own permissions, the person installing it, SYSTEM and Administrators may change it and every other user only read and run it (it took the drive's, where every account may add files: a DLL left there would have run inside Cue); the installer imports only Windows' KnownDLLs and loads `dwmapi.dll` and `shcore.dll` from System32 (a `dwmapi.dll` in Downloads would have run inside it), and the build checks it (`tools/check_imports.py`); its cleanup's `cmd.exe` by its full path; every helper (thumbnails, subtitle sync, episodes' sound, shader warm-up) in a job of one process with no clipboard, no system or display settings and a quiet crash (`src/win/helper_job`); the thumbnails' and the warm-up's engines open no reference a file points to (`access-references=no`); Cue's process takes Windows' own DLLs from System32 first and none at low integrity; the updater TLS 1.2 or newer. `folder_access_test`, `hardening_scan_test`.
- **updates signed by the author, and no DLL beside Cue.exe** (the author's "do what is best", 2/12; docs/SECURITY.md): the updater installs a new version only with the author's own signature beside it (`Cue-<v>-Setup.exe.sig`, ECDSA P-256 over the version, name, SHA-256 and size; two keys in Cue, a principal and a reserve; a release without it is not offered, a bad one deleted unrun; `tools/sign_update.py`, and `tools/release.sh` signs before publishing); Windows' DLLs that are not KnownDLLs are delay-loaded by Cue.exe (loaded at first use, from System32 first), and the build checks its imports; a folder the installer makes is protected whatever its name. `update_sign_test` (+ `.py`), `update_verify_win_test` (Windows), `folder_access_test`, `hardening_scan_test`.
- **subtitles found online, as OpenSubtitles asks of apps** (their terms for integrators, 1/12; `src/core/sub_net`): every request names Cue ("Cue v1.5") and carries the key, the file's too; at most 5 requests in any 1.1 s for the whole app (one pacer, shared by a search and a download); a 429 ("too many requests") is asked again after its Retry-After or after 1, 2 and 4 s, and still there it says "offline", while only a 406 is the day's limit (a 429 used to read as the day's limit); redirects are followed up to three times, https only, and only to the service's own hosts (opensubtitles.com, opensubtitles.org and their subdomains), a POST staying a POST but for a 303. A download's first link is still only `https://www.opensubtitles.com/download/`, and what comes back is still taken only as text and written again by Cue. `sub_net_test` (with a pretend service: waits, redirects, the pace across calls); `fuzz_proto` sends it broken addresses too.
- **the online page credits OpenSubtitles.com** (their terms for apps, 1/12; Biel's choice "A" of two, 2/12): its last line, under "search again", says "subtitles provided by OpenSubtitles.com" in grey with the name white, a link to https://opensubtitles.com (underlined and a hand under the pointer, as About's credit). The page grows only as wide as the line needs (Portuguese 14 px, English 58). New words in 8 languages (`online.credit`). `online_subs_view_test`.
- **the person's own OpenSubtitles account** (the service's terms, 1/12; the author's choice "A", 2/12; docs/SECURITY.md "1.5"): once the day's 5 downloads without an account are used, the notice says "limite de hoje atingido | entrar" and the online page offers "entrar com sua conta". Its page in the subtitle menu: "conta do OpenSubtitles", the name, the password (dots only, no "show", a paste in but nothing to copy, no undo, one line, capped; the player's keys wait while a field has the keyboard; wiped when the page is left any way), what the last try said ("nome ou senha não conferem", "entrando…", "tente de novo em 30 s"), "entrar", "não tem? criar uma conta" (the site). Signed in: "conta: biel · sair", and the version the limit stopped is fetched with the account. New words in 8 languages (`account.*`). The password used at once and wiped, never kept or logged; sent only to the api's login, TLS 1.2+, never through a redirect, one a second; three refusals in a row and the next try waits (30 s, doubling to 5 min); the session (token, host, expiry) in Windows' Credential Manager for this PC only; the token only with a download or signing out, only to the host the request starts at; a refused or expired session forgotten; signing out tells the service. `account_view_test` (the page, the fields' rules, the password never in a row, wiped on leaving), `sub_account_test`, `account_secrets_test` (reads the code: never logged, never in a row, the keys to the field first, nothing to copy, the certificate never ignored, the login never redirected), `sub_net_test`, `menu_fit_test` (the account's page on every window).
- **a subtitle line cut at its size limit inside a tag** (`fuzz_proto`, 2/12): a line over 400 bytes cut in the middle of `<i>`, `<font>` or `{\anN}` kept the half tag, and written again lost it, so the file was not itself the second time. The half tag now goes whole. `sub_clean_test`.
- **version 1.5**: `version.h` (1.5, the Store's 1.5.0.0), the READMEs, the sources notice, the licences and the engine's manifest (`Cue-1.5-Engine-Source.zip`: the engine, `libmpv-2.dll`, is 1.4's, unchanged). What's new on the home keeps 1.4.2's cards until 1.5's are drawn.
- **next episode by itself, or not** (GitHub #25, a film only; music always goes on): the queue's new switch "auto-play", in its header beside close, on by default. Off, the notice at the end still names the next episode, and a click plays it; nothing starts on its own. A film from a folder, with no list of the person's own, shows in the queue with the folder's next episode (to read and to play; never dragged, removed or cleared). `auto_next_test`.
- **balanced volume, on a clip:** its switch still works (a setting for every film) and says "films only" in grey beside it, where nothing changes.
- **several audio tracks played together by mistake** (GitHub #25: a film with six tracks played them all at once): tracks with no language and no name were taken as a recording in parts. Now they also need a sign of one (named for what they hold: "Mic", "Desktop Audio", "Discord"; or the file named as recorders name it: "2026-11-30 21-14-03", ShadowPlay's, "Replay"), and never when a track is a surround mix or the tracks are unlike. `multitrack_test`.
- **balanced volume, gentler and never on a clip** (Biel, 1/12): turned on or off, the sound goes down over 160 ms and comes back over 450 ms, eased (it was 8 ms, 60 ms of silence, 30 ms: a cut); and a video under 10 minutes (a music video, a trailer) never has it, the same line as the subtitles found online.

- **balanced volume** ("volume equilibrado", in Settings under smoothing, with its own picture; first the audio menu's last row, moved on 30/11 because that menu shows only for a film with several sounds): for films, the loud parts held down and the voice forward, so the volume needs no hand between an explosion and a whisper. One switch, off by default, kept for every film (`even_volume` in `state.json`, written only when on), never for music. The engine's own filters (`even_volume_af`, `src/core/audio_mode.h`): a surround film comes down to stereo with its centre a little forward and its surrounds back (a stereo film passes as it is); a gentle compressor (over -24 dB, a third of what passes, 1 dB of makeup, so the voice stays where it was); a limiter at -1 dB, so a 5.1 downmix no longer clips (an explosion of the test film reached +5.3 dBFS before). Chosen over `dynaudnorm`, `loudnorm` and `speechnorm` by measurement (`tools/medir_som`: a 5.1 test film with a constant 19 kHz tone that shows the gain at every instant): it starts right after every jump (the look-ahead filters started 6 to 13 dB off and held up to 16 s of sound), lowers nothing before a bang, leaves the pauses alone, costs about 0.2% of a core. An explosion 24 dB over the voice ends 11 dB over it (9 dB on a 5.1). Set file-local as a film opens (no fade needed); turned on or off while it plays, the filters are rebuilt under the jumps' own fade, in place (`SeekFade::in_place`: out in 8 ms, 60 ms of silence, in over 30 ms, no restart awaited; a jump or a new file meanwhile sends the change first, `App::flush_in_place`). The volume and the fades come after the filters (the engine applies its gain at the output); the subtitle sync's helper has its own engine and still hears the film as it is. New words in 8 languages. `even_volume_test`, `seek_fade_test`, `hidden_playback_test`.
- **subtitles found online** (only in a build made with the service's key, `osdb.key` beside the Makefile, kept out of the repository; without it the row never shows). The network half (`src/win/sub_online.cpp`): WinHTTP over https, no redirect followed but to the service's own api and download hosts, answers capped; by the file's hash first, by its name when nothing matches it (the title, and the year or the season and episode as the service's own fields; the answers kept only when the service says they are this film's or this episode's). The app (`src/win/app_online.cpp`): a film with no subtitle in Cue's language, heard in another, asks once; the yes turns the automatic on, and from then on such a film looks on its own and puts the best on. Each version is fetched once a film, written beside it ("Film.pt-BR.srt") or in Cue's own folder. The interface: the subtitle menu's **online** row (the author's choice "A" of three, 30/11), its page with **automatic**, the versions found told by where the film came from and how it looks ("WEB · 1080p", "Blu-ray · 720p", "4K · HDR", from the release's name) and a word only where it matters ("your file" for the exact version, "most downloaded" once, "by AI"; two alike say their group; a name that says nothing is "version n"), and **search again**; the first time, a question ("subtitles in English? | search") with the globe and no check mark. The portable half (`src/core/sub_fetch`): when to look (no subtitle in the person's language, inside or beside the film, the sound in another; never on its own for a sound that names no language, or beside a subtitle the person put there), OpenSubtitles' hash and queries (sorted, lowercase, as the service wants), the best first, its download link checked (https, the service's own host), and a downloaded file taken only as text (srt, ass/ssa, vtt confirmed by content, 2 MiB at most, UTF-8 or Windows-1252/UTF-16 turned into it, never a page or an archive) and named by Cue beside the film. New words in 8 languages. `sub_fetch_test`, `online_subs_view_test`; `fuzz_proto` sends the service's answers, links and broken subtitles too.
- **subtitles found online, safer** (Biel, 30/11): a downloaded subtitle is never the file that came from the network. Cue reads its timings and words and writes a new one (`src/core/sub_clean`): srt and vtt as srt (italic, bold, underline, a colour, `{\anN}`), ass and ssa as ass (the styles in the standard order, and per line the tags for the font, its size, colours, border, shadow, place, fades and karaoke). Fonts and pictures inside the file (`[Fonts]`, `[Graphics]`), drawings (`\p`), transforms (`\t`), shaped clips, unknown tags, comments and control characters are left out; every number is held in a range, lines and files have a size. Written again, the result is itself (checked on 600 000 broken files). Downloads come only from `https://www.opensubtitles.com/download/` (the one address the service uses), and the service busy (503) is asked once more after a moment. A sound that names no language counts as another one, unless another sound or the file's name says otherwise; opening the online page with nothing looked for looks. `sub_clean_test`; `fuzz_proto` checks that a subtitle written again stays the same.
- **dragging the timeline, exact** (Biel, 30/11: "umas puladinhas"): it showed only keyframes, so the picture hopped between them, behind or ahead of the hand. A fast hand still gets the quick keyframe pictures; a slow one (under 120 interface pixels a second), or one resting a moment while it holds, gets the exact frame under it, one at a time (the next sent once the engine has shown the last: an exact jump over another restarts its decoding). Release is the exact jump with its fade, as before; music is unchanged. `scrub_exact_test`.
- **subtitles online at work, and after the film opens**: looking online waits until the film plays (3 s after it opened: the hash reads the file's start and end, which the engine reads too). While it looks, the words "procurando…", "automático" and the subtitle menu's "online" carry the light the sync's "listening" has, and the switch breathes in the film's colour.
- **the taskbar's preview buttons**: with a full-screen window over Cue, "next" on the preview changed the cover but not the title (Cue counted itself covered and stopped drawing, while Windows showed the window on the peek). A click there counts Cue in view for 4 s.
- **`tools/medir_som`**: the normalizer candidates measured outside the app, on a made-up film (`medir.py`) and on real films through the engine (`cue-som.exe`, `make sound-level`).

## 1.4.2 — 2026-11-26

- **subtitles on time, by ear** (a study of 23/11, "Cue · sincronia automática de legendas", then the author's choices over three days): a subtitle that comes early or late is fixed by Cue listening to the film. A helper process (`Cue.exe --sub-sync`, `src/win/sub_sync.cpp`) opens one engine for the whole analysis, jumps from stretch to stretch, runs each stretch's sound through a speech detector (libfvad, the WebRTC voice detector, in `third_party/libfvad`, BSD-3 with WebRTC's patent grant in `LICENSES.md`, `COPYRIGHT.md`, the package's `licenses` and Cue's licence reader) and keeps one byte every 10 ms, the rest thrown away. The sums live in `src/core` (`sub_sync`, `sub_ref`, `sub_sync_plan`, portable): a text track inside the film is checked by sound and used as the reference when it agrees (weighted by line starts and ends); without one, 8 stretches of 90 s by the rhythm of the lines; a shift is applied only when the second-best answer scores 0.50 or less. Cuts (a subtitle that is right for an hour, then 30 s off) are looked for only from the inner track or the whole film, each piece checked on its own (with 8 stretches only, the search could invent a cut: 21 lines pulled 535 s back on a test film). Measured on the author's PC, 4 films, 24 runs: every subtitle 3 s late fixed (−2.80 to −3.09 s), every wrong subtitle refused (second best 0.80 to 0.98), every good inner track used and every bad one noticed; 8 × 90 s in 2.0 to 3.5 s, the whole film in 9.7 to 57 s, 26 to 32 MB of memory (the prototype took 221). `sub_sync_test`.
- **the sync on its own, silently**: an outside text subtitle, or a text track inside the film, is checked as it comes in, on a track with no delay of its own. Nothing is said: the subtitle just shows at the right time (the notices "subtitle fixed" with undo, "the subtitle is already right" and "couldn't be sure" only when asked for). Without certainty nothing changes. The whole film is then listened to in the background where it may run, and its answer used when it is surer. The result of every run goes to `cue.log`, without file names. What is not speech is left out of the fit: sounds in brackets, parentheses or asterisks, the wide brackets of Japanese and Chinese subtitles, the four music notes, ASS signs, songs and effects (`\pos`, `\move`, `\k`, `\p`, a style named so), and notices and credits ("Downloaded from", sites, @handles, a release's labels).
- **`a` fixes the open film now** (in the keys' list, which has 26 rows); it runs anywhere, on the network too. The notice says what happened and **undo** brings back the delay, speed and track of before.
- **the subtitle menu's "auto sync"**: a switch (as the iPhone's "set automatically"), on by default and without a number: the automatic one looks after it and nothing else shows. Off, the row "delay − 0.0 s +" opens under it as a drawer (the words in their final place, uncovered as the row grows, never over the switch; the menu's height rounded up, no scroll bar flashing); on again, it closes. The switch is per film (a new film starts on). While Cue listens, a light runs through the switch's words and the switch breathes in the film's colour (with reduced motion, "auto sync…"); opening the menu checks a track never checked. z, x, the phone or the next line count as manual for that track. A picture subtitle (PGS) shows only the delay row. New words in 8 languages: "auto sync", "delay".
- **the delay**: kept per track in `state.json` (`syncs`: delay, speed and corrected copy; the old per-file `delay` still holds for tracks without their own). A small back arrow, drawn thin as the minus and plus, shows before − when the delay is off zero (a 0.2 s fade) and sets it back (Enter on the row too). Holding − or + repeats, faster and faster, with a 1 px tick on the number at each step.
- **each line ends when the voice ends** (`src/core/sub_fine`): after the whole film is heard, a line of a subtitle Cue is sure of that goes away while the person is still talking stays until the voice ends: 1 s more at most, never over the next line, never waiting for a voice that runs into the next line, only with clear speech (not under loud music), never shorter. Moving each line's start to the voice was built and measured too, on the sound of the author's own films (`tools/sub_fine`, the sound as the helper hears it, 8 kHz mu-law): about 7 lines better for each one visibly worse, and nothing gained on Twin Peaks (two people talking over music are one voice to this detector); the author chose the ends alone (24/11), so no line gets worse. Starts stay in the code (`fine_tune(..., true)`), measured, for a better detector. Lines that leave with the voice still on, on a messed-up subtitle: Mother Mary 523 → 438, RuPaul 293 → 207, Teenage Sex… 201 → 161, Todo Mundo em Pânico 6 382 → 304; about 0.4 s more for each line that waits. The corrected copy takes the track's place in the menu with its name (an inner track is read again with its words for it). `sub_fine_test`.
- **the sync never weighs on the PC**: the helper runs in its own process (if it breaks, the film plays on), dies with Cue (a job), at Windows' lowest priority and background mode. On its own it runs only with the film on this PC's disks (an external drive and OneDrive too, for the short stretches: they read about 10% of a file that is being read to play anyway), never on a network share, with software rendering, two threads or fewer, or battery saver (`device_tier.sub_sync()`); the whole film only on mains power. It is watched by its progress, not a clock (the bytes Windows counts it read and wrote, every 2 s): 2 minutes without moving is a hang and it is ended; 60 minutes at most for the whole film, 5 for the stretches; a slow disk takes the time it needs. "Not sure" is an answer and is kept. A helper that breaks has that subtitle tried again at the film's next opening, then after a day, then after a week (a new Cue or a changed subtitle starts over). Three different films in a row with it breaking make the automatic one rest until Cue opens again (in memory only; the count is kept, so a PC still in trouble rests again at its first break; a run that works ends the rest; `a` always works). Each result keeps a print of what was heard (the subtitle's words, or the film's size for an inner track) and the analysis' version, and is made again only when that changes: the same film moved or renamed reuses it. The corrected copies (in Cue's folder, never beside the film) go when the film was watched to the end, was not opened for 14 days or left the recent list; the folder stays under 20 MB; done once at start, on a lowest-priority thread. Only a few fields more in `state.json`, no new files. `sub_sync_cache_test`.
- **the sync on weaker PCs** (the author, 26/11: "não queria atrapalhar as pessoas que têm computadores mais fracos", and no dropped frames): its work is the processor's and the disk's, not the graphics card's, so the PC is told by its threads (`DeviceTier::sub_sync_whole`). 6 or more: as above. 3 to 5 (an i3, a Pentium, a Celeron): the short check alone, once per subtitle; the whole film is never heard on its own (and the ends of the lines keep their own timing). 2 or fewer, or drawing by software: the subtitle menu's switch starts off (it was on, and did nothing); turned on, or with `a`, the stretches run. On any PC, while the automatic listens on its own, the film's dropped and late frames are watched: 4 more than when it started and the helper stops, and the automatic rests until Cue opens again. `sub_sync_test`.
- **a film opened while another plays** (a double click in Explorer with Cue open) was never looked at by the automatic sync, only the first film of each start: the subtitle's kind (text or picture) reaches Cue a moment after its track, and the track was seen still without a kind. It is looked at when the kind arrives.
- **subtitles on by default**: when nothing was chosen by hand in a film, Cue picks a subtitle in the person's order (chosen by hand before, Cue's language, Windows' region, English); with the audio in the person's language, only a forced one. The engine's rule that turned off English subtitles on an English film is gone.
- **a folder on the home** (asked by a user, the author's drawing of 24/11): **show a folder…** in the home's ··· (it takes the place of "open folder"; dropping a folder on Cue still plays it all). The home's column then shows that folder, newest first, subfolders two levels down and a series' episodes on one row, "continue" on top with the recent list on. The top of the ··· chooses what the column shows (recent or the folder, with ✓; × takes the folder away). Nothing watches the folder: it is read again when the home comes back, off the drawing thread, with a cap on items. No file is opened to make a picture: a file never opened shows the picture Windows already has, or else one made by Cue's helper from a file on this PC's disks (in memory only with the history hidden); a network or cloud folder shows names only. A folder that is gone shows its name in grey and "the folder isn't here". `home_folder_test`, `home_folder_view_test`, `home_folder_win_test` (Wine).
- **the history in the person's hands**: Cue always keeps what it remembers of a file (its place, tracks, delay and sync). **show on home** in the ··· only hides the recent list (the switch stays still under the pointer, and the menu rises or falls with the column, always hanging from the ···); **erase history** erases it all, with **undo** on its own row, no dialog box. The phone remote gets the empty list, and the list again on undo. The pictures of erased films go from the `thumbs` folder when Cue closes (and when Windows shuts down), not at the home's next showing. `home_show_recents_test`, `recent_thumbs_win_test`.
- **the home's Settings beside the eyes** (the author's own drawing, 26/11): with the list, Settings opens beside the eyes and their two lines, its middle on the column's, the rows on the left and the picture with each row's tip on the right; the list stays in place under it, dimmed (`HomeView::kListDim`, 0.62), and comes back whole when it closes. Without room beside the column it rises from "settings" as before; with the list hidden it opens right of the two lines. The room beside is measured from the lines' end plus the eyes' reach (the eyes step in size with the window, and the room came and went with them). The "i" animation (the picture coming in or going, the menu widening) now carries the picture panel's strip beside the title: its top edge and the thin line no longer appear at the end. `home_settings_test` (160 windows), `home_menu_sizing_test`.
- **open menus while the window is sized** (the author's screen recordings of 26/11): the interface's scale holds while an edge is held, and the menus were laid out in it, too big for the shrinking window, then jumped on release. Menus are now laid out mid-drag in the scale the window will have on release, and stay on screen adjusting: picture on top, beside, closer, smaller, always in the same direction. Settings' fitting order is fixed. Over the home, Settings is measured for the room above (or below) its line, not the whole window, and decided afresh for the line where it stands. Measured on the views (seven screens, the four sizes, height and width, held and settled): its place changed 605 times and the list stepped out or back 459 times; now 16 and 32, once each way, where the smallest windows leave nothing else, and never roomier in a smaller window but where the interface or the eyes step down a size; mid-drag as on release (1612 sizes). Shrinking, the sheet across gives up the rows' air, then takes smaller pixels down to the smallest interface size's, and only then turns into a column, once. The film's black bands during a drag are the engine's and stay. `menu_sizing_test`, `home_menu_sizing_test`; under Wine with `tools/wine_e2e/sizer.cpp`.
- **the first song without a stall** (the author's screen recording of 26/11: after installing again, the passage from a film to the first song stood still for 1.07 s): the engine compiles each shader the first time it needs one, on the thread that draws the picture, and a song with its cover needs some twenty a film never uses; they are kept in `shader-cache`, which the uninstaller takes with the rest. Now, the first time Cue opens (after installing, a new version, other graphics or a cache gone), 1.5 s after its engine is ready and whatever Cue is doing (the person who opens Cue for the first time rarely rests at the home, and Cue opened by a file never shows it), a helper (`Cue.exe --shader-warm`, `src/win/shader_warm.cpp`) plays, the songs first, a song with a JPEG cover, one with a PNG cover (each kind brings its own colours, and the shaders change with them) and one in the other look (their passes first, some 10 s, then the sizes around Cue's framing), then two tiny films (H.264 8-bit scaled up, HEVC 10-bit scaled down, sizes swept in small steps), in an engine set up like Cue's, in a cloaked window on the screen Cue's picture is on (each screen has its own colour measures and bit depth, and the shaders are written for them: from a window out of every screen, Cue found 8 of the helper's 100 shaders on the author's 4K 10-bit screen), at the lowest priority of the processor and of the graphics card, turning on each of the shader's passes and Cue's framing of a song for that window, and taking the engine's picture of the window after each, as Cue does when a song goes to the mini player (drawn off the screen, with shaders of its own: the first mini player stood still 1.2 s); the engine keeps each one in the same folder as it is made, and `warm.txt` says it was done (written once the songs are, the films' few shaders after). A file opened meanwhile does not end it: Cue holds it still (suspended) while a film is open, playing or paused (the timeline's preview was unsteady beside it with the film paused, the author's test of 27/11), and for a file's first 3 s, and lets it go on at the home and beside a song, where it draws paused, one picture per step, next to nothing for the graphics card (a film lost frames beside it in the author's test; held beside songs too, the next kind of song was never ready). Not on software drawing, nor while Windows saves battery. Measured under Wine with an empty cache (its HLSL compiler made to accept `atan2` for the test only): the first film 22 compilations → 0, the first song 36 → 2 (the first of them also pays the compiler's own start, once a session). The media are made by `tools/make_shader_warm_media.py` (65 KB).
- **the song's light, three to four times quicker to prepare**: in the three passes of the song's light, the cover's eight colours were picked by an eight-way branch on every read, inlined a dozen times in each pass, and Microsoft's shader compiler (`D3DCompile`, which every Windows uses for these) took 450 and 780 ms on the two largest, the picture standing still meanwhile. They are now read once per pixel into an array and taken by number (`CUE_PAL`, `pal_load`): the same light, 142 and 200 ms on the author's PC (the HLSL from his own engine log, timed with his system's compiler). So the first time a kind of song is shown, before the warm-up has done it, it stands still a third as long.
- **the room's light, in the manner of a spring** (the author: "make the change less noticeable, or a more fluid and beautiful mix", 27/11; measured first, then four ways shown side by side, his choice the fourth): the halo's 26 zones are sampled a little over a second apart, never more often, so a cut is always seen late; the light had a four-stage breath that added ~0.4 s and a long tail, went from one sample to the next over the whole wait (a pan was followed a whole sample, 1.6 s, behind), turned through hues between far colours (orange to blue by a pale pink) and showed a 0.9 s shot in the next one. Now one engine (`src/core/light_flow.h`): a sample about where the light was heading is a moving shot, followed by a critically damped follower that carries the pace on (at three quarters, only when the last two changes agree, never further than the last step: 0.6 s behind a pan, ~7 levels past its stop); a sample far from it is a new shot, a spring with no bounce that starts with the light's momentum (a cut in the middle of another turns from where it is, with no jump) and blooms from the two places of the edge that changed most, meeting between them in 0.35 s (with reduced motion, all at once); near hues turn along the arc, far ones (90° and more) go straight in OKLab, as WebKit's `color-mix`: neutral for a moment, never a colour that is in neither shot. What the springs chase comes in over 0.1 s, so a change starts with no jolt (it took 8 then 14 levels in its first two frames; now 2, 5, 9). No sample more; a tick 8.3 → 3.2 µs. Small colour steps go out on the next frame where a paint of the halo costs under 3 ms (every other frame before), and the light coming in or going out runs on the display's frames, up to 60 a second (on the 30 Hz poll, late while a film opens, it showed a dim step, stood still 2 s and rose at 15 a second). Closing Cue, the light now fades whole with the window, by its opacity alone, on a thread of its own that starts before anything else (gathering back into the window, its edge stood lit while the window faded, and the focus leaving the engine's window and the window hiding held the window's thread: the author's video of 28/11); `cue.log` notes when it began and ended. A light that would change on the cut itself, from the file's keyframes, was measured and left out: the author's films all have them at a fixed spacing (`tools/keyframe_cuts.cpp`, `cue-cortes.exe`).
- **lighter drawing**: a half-transparent picture (the "continue" light at rest, the "show pictures" change, a menu opening, what's new coming in) is painted 4 pixels at a time, with the same sums: the same pixels at every opacity (`raster_test`). At 3840 × 2160 and 175%: the home with pictures at rest 2.77 → 2.02 ms, a menu 3.00 → 2.16, the "show pictures" change 7.94 → 4.16 ms. Memory after a film under Wine stops at a ceiling (almost all of it the video engine), a folder of 2000 files and the sync were already light. `tools/benchmark_redesign` measures the home at 4K with a menu, the list hidden and a folder.
- **Explorer's pictures follow the PC's handler** (GitHub edition; the author's PC, 26/11): with the K-Lite Codec Pack, Icaros is named on `.mp4`, `.mkv`, `.mov`, `.avi` and the music types; VLC names no handler, so H.264 at 10 bits had pictures with VLC and plain icons with Cue (Cue's types named Windows' handler, which cannot read 10 bits; a fresh copy of the file, never seen by Explorer, confirmed it). Cue's types now name the handler the PC names on their extensions, Windows' own when none is named or the one named is gone, checked at every start; the extensions' own keys are never written, and nothing is written when nothing changed. `open_with_win_test` (Wine, the registry redirected). The Store edition is unchanged (its package declares the types).
- **a film whose first frame is black** (keyframes every 5 s) gave the home no picture (it was taken, found black and dropped): it is tried again at a quarter, the middle and three quarters.
- **the bar of a square video** (1:1, and slightly portrait up to 1.15): it was too small, then too big in a larger window; the default size now grows the bar to about 70% of the width (small 60%, large 78%, largest 84%; the author's choice, B), and a slightly portrait video no longer takes a phone video's 15% less.
- **the mini player's timeline**: it answered only 3 art px around its thin line, so the preview went and came back with every small move. The whole lower strip answers now, and with the pointer on it it holds as the pointer slips a little; out and back within half a second, the picture shown stays until the next one comes. `mini_timeline_hover_test`.
- **the subtitle menu with many tracks**: a long subtitle name widened every large menu, Settings too (it now ends in "…"), and a film with 32 subtitles made a menu nearly the screen's height (10 rows at most, the rest scrolls). The keys' list in Cue's smallest window drops the groups' names, half the keys in each column.
- **"medium" is "standard"**: the interface size Cue uses by default (a new install, Ctrl 0) is called standard in 8 languages: padrão, standard, estándar, standard, Standard, стандартный, 標準, 标准.
- **what's new** (`CUE_NEWS_VERSION` 1.4.2, shown once to those coming from 1.4 or 1.4.1): three cards, each with its own short animation: subtitles on time (the film's voice and a late line sliding under it and lighting up), a folder on the home (the folder and its files coming in, newest first), your history, your call (the "show on home" switch turning off and the list fading under it), in 8 languages. `news_view_test`.
- **closing Cue**: the light around the window had one step and then stood still while Cue saved, let the phone go and waited for the engine (up to 1 s): it stayed on the desktop after the window had gone. The sound stops first, the light goes out within Windows' 0.15 s closing animation and its windows go right after; the rest happens unseen.
- **fixes**: the history's **undo** no longer goes after opening **language ›** and coming back; an external drive or a USB stick put in on the same letter is recognised (a drive's being external was kept for the whole session; it is asked again when a drive comes or goes); the mini player's subtitle menu has the full player's room and its ··· the same margin both sides.
- **version 1.4.2**: `version.h`, the READMEs, the sources notice, the licences and the engine's manifest (`Cue-1.4.2-Engine-Source.zip`: the engine, `libmpv-2.dll`, is 1.4's, unchanged).
- **music's strip, as the author drew it** (28/11): the low, wide window. The cover takes 80% of the height (was 72%), with more air before the words (0.36 of its side); the title at one and a half the type and only the artist under it (`PlayInput::music_by`: the album stays in the other compositions); previous · play · next 44 art px apart, right after the words, so a wide window keeps cover, words and playback together on the left instead of a void in the middle. Wide enough (by the words' own width, 16 px of slack), the strip takes the timeline between its two times, both at the title's size, previous · play · next at its right end and the pause a little larger, on the drawing's measures (36 · 26 · 16 · 41 · 49 · 61 art px); the time under the pointer rides under the line, its tag a px of art larger all round. Without a cover the engine's spectrum (768 x 400 of the scene for a 520 cover, `kMusicSpectrumW`) is framed smaller, inside the cover's square: it ran over the title's first letter. The room's light no longer ends on a straight line where the picture stops in the middle of the window: in the strip the edge pass eases it into the window's colour over all the room right of the cover (`music_edge_fade`; no shader change). `music_strip_test` (840 windows: 460 x 96 to 3840 wide, 100–200%, four sizes, cover and spectrum).
- **a song opens from black**: the opening iris, an ellipse of pixels on the picture, cut music's padded room (the cover's top in steps, a dark oval with a hard edge, the window's corners black until its last frames). A song's whole composition and the window around it come in from black instead, as it leaves on Esc.
- **the sound without pops** (the author: "pipocar" on Esc and as a song opened): Esc's fade stepped once a picture frame, a fifth of the level at a time (more when a frame came late); it runs on its own ~10 ms timer now, eased at both ends, and the engine stops only after a moment of silence. A song starts from silence and breathes in over 30 ms once it plays; one that was playing breathes out over 8 ms before the load cuts it (`load_soft`, the jumps' own fade). A second arrow press while the first jump was silent put the sound back at full for a moment: no longer.
- **the phone's subtitle menu follows the automatic sync**: its switch (text subtitles, as on the PC), "listening" with a light running through the word, the new delay a moment with **undo**, "not sure" only when asked from the phone; off, or a subtitle of pictures, the delay by hand. The state's `sub` carries `sync`, `ph` and `undo`; commands `subsync` and `subsyncundo`. `remote_sync_browser`.
- **dead code removed** (from omnizs38's pull request #24, the parts still dead in 1.4.2): 21 unused strings, the home's unused "covers" menu item, the dock's never-started resize glide, `WinDragEnd`, the observed path, `MiniFx::cloaked`, `CoverTurnWindow::angle`, `DeviceTier::integrated`, `FrameCache::lower_bound`, `card_scale`, `thumb_art::average`, `Overlay::view`, `shell_thumbnail`. Kept: the LZMA SDK untouched, the generated icons and sprites, `scene_contrast`, and the "N days / weeks / months / years ago" strings the folder on the home uses.
- **maximized from the narrow strip** (28/11, the author's performance run): with a song open, the narrow strip maximized froze for 8 s and Cue closed (exit code 3). The engine drew its first frame at the new size with the strip's zoom and pan, the picture far off to the left and a crop one pixel wide. The song's framing for the new size is now said before the engine's window takes it (`App::frame_for_new_size`), and a framing that would leave none of the picture in the window gives way to the frame's own.
- **the sound from where it is** (29/11, review): a jump cancelled in its silence (Esc, the next song, a new file right after an arrow key) put the sound back at full for a moment, a pop; the mini player's card turn began the old song's fade out at full although its turn had silenced it already, the old song back for 8 ms at every turn. The fades now start from the sound's own level (`SeekFade::out_from`). Window glides with a song send their framing without waiting for the engine. `tools/fuzz.sh` links the speech detector again (the fuzzers had not built since the sync came in).
- **music's bar with its background, as wide as the composition** (29/11, the author): it took the film's rule (44% of the window, at most 360 art px), so in any roomy window it stood at the least its buttons need, crowded. In music's roomy composition it now reaches from the tip of one wing to the other, never narrower than before; the same box, buttons and order as the film's. Films keep their bar as it was.
- **the floating plates** (29/11, the author): the buttons' names, the time over the line, the notices and the sign in the middle speak the menus' own language: their black, their edge, their corners (they were a lighter grey with a single step, a sticker next to a menu). The names and the time point at what they name with a caret of three art px in the same edge, and the line marks the place the time points at. Notices land an art px past their place; the check of "done" takes the switches' colour (the film's); their button reads as a menu's line (its icon dim, its words white, the menus' hover), and a line at their foot shows the time left to reach it. Resuming shows "from the start" as its own button beside the time (it was there only under the pointer). The phone's skip, volume and "what did they say?" show the keyboard's own signs at the window's edges, not the old figures in the middle.

## 1.4.1 — 2026-11-22

- **the welcome on a laptop**: at 125% or 150% display scale it came at the 100% screen's size, a step smaller than the home and its own controls. the window's first size reaches the interface from inside `CreateWindowExW`, before Cue had asked the screen's DPI (`dpi_` was 96 there), and the welcome kept the page scale it made then (it was made again only for a new window size). the DPI is now read from the screen before the window is made, and the welcome's page scale is made again when the interface's own scale changes under the same window (`OnboardingView::page_s_base_`). at 1920 × 1080 and 125% the welcome is 2 px per art px, as the home (it was 1.5); 100% is as before. checked in the real Cue under Wine at 120 DPI.
- **check for updates from the home's settings**: the answer ("you already have the latest version", no connection, GitHub busy) took the place of **open a file** on the home's line, so **open a file** and **settings** went away, and it stood under the settings panel, where it could not be read. with the panel open over the home the answer now takes the place of **check for updates** in its own row for 3.5 s (after "checking for updates…" there: the question, then its answer, in one place), with a tick when Cue is up to date, then the row comes back (`App::update_reply`). the sheet keeps its width (its pages are measured with the row at rest); a newer version is said by the row itself ("update to x"). any other message over the panel comes at the top of the window, centred on it (the player's view is given the window's size first: it could still have an older window's width). the home's line stays as it was.
- **a song's long title** under the cover (the centred and the close compositions): it was cut at 1.7 × the cover's width (1.2 × in the close one) with the window's width free on both sides. a title that does not fit there even at the type's own size now takes the window's width, at that size, before it is cut; a title that fits is drawn as before. `tools/preview_music.cpp` with an 80-character title.
- **audio tracks by name**: an MP4 keeps its tracks' names apart from their titles (OBS writes the names given to its audio tracks there: Settings › Output › Audio), and the audio menu said "track 1", "track 2". the name is read from the engine's track metadata (`name`, or a handler that says something; never a muxer's stock "SoundHandler", nor an encoder's id such as `adv_record_audio_0`) and shown where there is no title. only the menus' words change: which tracks play (a recording's tracks mixed, the one chosen last time) is decided as before. titled tracks with no language ("und") no longer get a number after each name ("Game 1", "Mic 2"): only a name used twice does. `logic_test`, and in the real Cue under Wine with an MP4 named like OBS's.
- **a film opened from a home that was resized**: the film's window grows from the window's centre, so a home made smaller or wider by an edge opened the film off the screen's centre (at 1920 × 1080, a home narrowed to 900 × 560 from its right edge put a 1280 × 720 film at 124, 96). from the home a film's window now grows from the middle of the screen the window is on, as the home itself opens and comes back, however the home was sized or moved: the home is a place, in the middle (`App::film_centre_`; a first version kept a dragged home's place for the film, and the home then went back to the middle without it: the author's look at it, 22/11). files after the first, from the queue or the phone, grow from the window as before.
- **the preview helper when memory is short**: while Windows' own low-memory signal is on (`CreateMemoryResourceNotification`, raised only when memory is really short), the helper ends (its own engine and the decoder's frames, about 100 MB with a 4K film). the film plays on; the light keeps its last colours; the timeline's tip shows the time alone, never an empty card (also when a file's previews failed: it waited there for a picture that would not come). 30 s after the signal ends the helper comes back as for a new file. with memory to spare nothing changes (`App::check_memory`, once a second while something plays; `--low-memory-test` raises the signal for 20 s, 10 s in).
- **Explorer's pictures with Cue chosen by hand** (GitHub edition): Cue chosen through "Open with → Choose another app → Look for another app on this PC" is the `Applications\Cue.exe` entry, which did not name Windows' thumbnail handler as Cue's two file types do (since 1.4), so films and albums opened that way showed plain icons in Explorer (a report of 21/11). the entry names it now; `CueMediaTypes` `video-audio-6`, so a Cue already installed writes it again at its next start. the Store edition is unchanged (its package declares the types).
- **the list's names** ("the filename is cut short", a report of 21/11): a film's row says what it is, not its file name, as the home and Windows' media card already did (`card_words`): "Severance.S02E04.Woes.Hollow.1080p.ATVP.WEB-DL.mkv" is **Severance** with "S02E04 · playing" on the grey line, "Blade.Runner.2049.2017.2160p.UHD.mkv" is **Blade Runner 2049** with "2017 · 3 / 6"; dots and underscores become spaces and the release's labels go. a music video named "Artist - Title" shows the title, with the artist on the grey line. a title is cut at its end (the file name was cut in the middle, for its episode number, which the grey line now says); the remove button's room is kept only on the row that shows it; in a narrow list (a portrait window's, under 260 art px) a film's picture is a step smaller (44 × 25, was 60 × 34) and its words start closer to it: in a portrait window's list the name has about 60% more room. the pointer (or the keyboard's focus) resting on a row for half a second shows a cut name whole over the row's two lines, the grey line stepping aside, as a Mac list does (`QueueView::Item::dwell`, `expand`). the panel keeps its width. songs keep their file names.
- **subtitles as the window changes size and shape** (two studies of 22/11: "Cue · tamanho da legenda quando a janela muda", BBC, Netflix, VLC, the browsers; and "Cue · legenda maior sem virar três linhas"; then two looks of the author's: a first version that measured the subtitle file gave small words and lines over one another, a second that zoomed the words with the picture made them too small in smaller windows and took them out of the picture; the rule chosen is from his own drawing over his screenshots, 22/11 18:04): in a window taller than the film (half a 4K screen) the words were sized by the window's height and broke into three or four lines over the film. the words now follow the picture's reading side (the 16:9 frame inside the picture for a landscape film, the picture's height for a 4:3 one, its width for a portrait one; `subtitle_typography_scale`): larger than the window Cue opens in, in proportion; smaller, at a third of the rate (the cube root: a picture three times smaller has words 2.1 times smaller), never so large that a line of 64 letters would not fit the width the engine breaks at, which is a share of the picture's width (`subtitle_wrap_width`): two lines stay two in every window. a landscape subtitle keeps 12 of side margin at the opening window (it was 25); a portrait one takes 92% of the picture's width. the default style is size **36** with letter spacing **+1** (it was 44 and 0; a test build's 52 was too large, the author's look of 22/11 20:16): a line 5% of the picture's height at the opening window, the letters a little apart with the outline. a 44 kept from before (the old default, also a file's own style) becomes 36, and its letter spacing +1 when it was 0; a size or a letter spacing chosen stays (`state.json` schema 7; a test build's 52, schema 6, becomes 36 too). on a 4K screen at 175%, at 36: the opening window 72 px, maximized 104, full screen 108, half the screen 66, a third 52, a 960 x 540 window 39, a portrait video 51; at size 32 (the author's): the opening window 64 px, half the screen 58 (48 with the zoom of the same day), a square window 54 (37), a narrow one 35 (20); at 52: the opening window 105, maximized 151, full screen 156, half the screen 83, a third 56, a 960 x 540 window 42, a portrait video 74 (60, four lines then; now three). the background box, outline and shadow are the style's, as before. ASS kept in its own style and picture subtitles (PGS, VobSub) are not resized; the mini player keeps its own rule.
- **the subtitle style's spacing in every window**: **line spacing** was added in screen pixels, the same at full screen and in a small window, so a small window's lines ran into each other (−16) and a large one's drifted apart (+24); it is now a share of the letter's size (`subtitle_line_gap_share`: +44 is one letter's height, −16 the tightest each face allows, measured on its descenders and accents: Inter −0.23, the serif −0.30, the mono −0.26), the same look at every size. **letter spacing** above +10 was refused by the engine as the window grew (its limit is ±10 at its own reference size), so +10 gave two lines in one window and three in another: the size now reaches the engine as its scale (`sub-scale`, the reference size 44 kept), and letter spacing grows with the letters, always in range: the same lines in every window.
- **subtitles in the picture**: in a window with black bands above and below a landscape film, the words stood at 93% of the window's height, far under the film (half a 4K screen: 137 px below it, a third: 292). the position is now the picture's (`subtitle_window_pos`): at 93 the words stand inside the picture where they stand at the window Cue opens in, whatever bands the window adds, and rise over the controls when these cover the picture, as before. dragged into the band under the picture, they stay under it in every window with a band (a quarter of a line under its foot and lower in the band, as dropped) and at the foot of a window without one (`subtitle_picture_pos`, positions 100 to 200 in `state.json`); crossing the picture's foot while dragging they go from one side to the other, never cut by its edge. dragged anywhere else, they keep that place in the picture. ASS in its own style and picture subtitles are not moved.
- **where the engine draws a subtitle** (`subtitle_baseline`, `subtitle_block_bottom`): Cue's model of it was half a line too low (the hand showed under the words), and a first fix fitted at the default position (93) put the words 35 to 100 px too high elsewhere: the engine moves a subtitle by a share of the window's height less a part of the letters. measured again in the shipped engine, the last line's baseline at five positions (30 to 100), letter sizes 64 to 209 px, window heights 1447 and 2088 and with one to three lines: the model is within half a pixel of every capture, and the block grows upward one letter size per line. the hand, the lift over the controls, the dimming under a panel and the picture's position all use it.
- **the controls over a subtitle** (the author's look, 22/11 19:10: "a legenda muito próxima da barra de controle"): with the model too high, the controls did not see a subtitle under the picture in a resized window and covered its second line; a subtitle now rises to half a line of its own letters above the controls (it was 5 art px, close to the words at every size), so a larger subtitle keeps a larger gap.
- **contributed robustness ([#21](https://github.com/tinypeep/cue/pull/21), omnizs38)**: a broken engine sample (a NaN or infinite position or length) never reaches `state.json` (it was written as a bare `nan`, which made the next start read the whole file as corrupt and reset every setting); a second corrupt state is kept beside the first (`.corrupt-1`); the installer's `MZ` is read across HTTP reads; a folder of files dropped together is queued whole (only the first folder was); a queue entry is not called missing when the check itself could not run; queue paths match without case; a phone cover that failed is tried again; very large times are bounded before the phone page; a file named `-x.mp4` opens (only `--` starts an option); the window-restore code switched off on 15/11 is removed; tests in GitHub Actions and natively on Windows (`tools/native-tests.bat`). one change on top: a `state.json` that is there but cannot be read (an antivirus holding it) is asked for again three times over a quarter of a second, then the backup's settings are shown (not the welcome and the defaults), and nothing is written over the real file in that session.

- **the crash at a worker's start** (once in the 95-minute monkey of 17/11, `execute_native_thread_routine+6`, left open in 1.4): the MinGW thread library's, when a short worker made and let go (`std::thread(...).detach()`) starts while others end: it can start with its work missing (reading address 0). a program that only makes such workers, the way Cue does, crashed with the same address and instruction in 6 of 7 runs under Wine. Cue's sixteen workers that are let go now come from Windows itself (`core/detached_thread.h`, `start_detached`: the same contract, through `CreateThread`); the same program through it ran clean. `detached_thread_test`.
- **the home's pictures after a low-memory rest**: a film left while the helper rested for memory made the home give up its new pictures until another film had played; they now wait, and come when the helper may start again (asked every 5 s on the home, `T_MEMORY_BACK`).
- **a `state.json` held when Cue started** (an antivirus, a sync client): nothing of that session was saved. at the first save after the file can be read again, what the session changed goes over what the file says (the rest is the file's; the list of files by path, newest first) and saving works again (`SettingsStore::unblock`). `state_limits_test`.
- **a folder of more than 512 files**: "the list is full" was said twice.
- **a lighter music player** (the author: "the music player feels heavy and stuck", 22/11; measured first, then the three changes he chose of a list of five): a song is a 1920 x 1080 picture made 60 times a second and drawn over the whole window with its light, and at the same window it gave the graphics card about five times a 1080p film's work on a 4K screen (3.8 on a laptop's 1280 x 720 window; Cue's own shaders run by the engine's renderer on the processor, per frame: the scaling 46%, the light show 25%, the room's light 12%, the cover's shadow 10%, the edges 7%). (1) **one pass instead of two, twice**: the room's light is drawn inside the light show's pass (each of its reads of the picture takes the room's light at that place, `bg_room`, `room`), and the cover's pass now also draws the edges, the list's veil and black and white, in that order (each only reads its own pixel): a centred song has 2 passes over the whole window instead of 4 (`tests/music_passes_test.cpp` evaluates the passes' `WHEN` as the engine does); the same picture: 23 pixels of 3.7 million differ by 2 levels of 255, the rest by 1 at most (rounding: the steps no longer go through a texture between them), compared at 4K in six states (centred, a tilted cover, the list open in black and white, the cover alone, the spectrum alone, the edges alone). (2) **the picture's scaling on a dedicated card** is `catmull_rom` (it was `spline36`: four taps a side instead of six; the author's choice, B, from three drawn side by side at 1:1 on 4K). Together: 919 → 695 per frame at the 4K opening window (−24%; the passes alone −10%), 300 → 251 at the laptop's (−16%). (3) **a song nobody sees** (minimized, or under a full-screen window) was still drawn as on screen, 60 times a second: it is now drawn the plainest way (`bilinear`, and the light show stays out, as it already faded while unseen), and seen again it is drawn in full (`App::update_music_rest`, `send_music_scale`). Only how the engine draws changes: its picture's chain is not touched (a first version of the same day added a filter step after it, `fps=2`: the song paused and came back on minimizing and the spectrum came back broken, the author's look of 23/11 00:26). The room's light, the cover's shadow, the edges, the list's veil and black and white stay, so the window comes back as in 1.4. Minimized at the 4K opening window: 514 → 309 per frame.
- **the preview helper during music**: the helper kept from a film (or started for the home's pictures) stayed open for the whole of the music that followed, idle, its own engine in memory (92 to 111 MB under Wine): music has no timeline pictures and its light comes from its cover. It ends as a song is set up (`configure_audio_mode`) and starts again with the next film, as for the first one.

- **a lighter ambient light around a film** (the author's list for heavy films, 23/11; measured first with 4K HEVC 10-bit HDR, 4K VP9, 4K60 H.264, a 2-hour MKV with three audio and three subtitle tracks, a 30-minute OBS-like recording with three named tracks and a light 1080p film): of what Cue itself does while a film plays, the halo around the window was by far the most (under Wine at 4K and 175%, a 1080p film: the window's thread busy 501 ms a second, 18 with the light off). Its picture was a list of every lit pixel (1.6 million at the 4K opening window, 14.3 MB), each one looked up again at every paint, and each of its four strips sent whole to Windows each time. Now the halo is a list of runs of one colour (along a row of the top and bottom strips, down a column of the sides: 160 thousand at that window, 1.8 MB); a run whose colour did not change is not written again (a light flowing slowly changes a few levels at a time, and its faint outer pixels often not at all); a strip none of whose pixels changed is not sent, and one that changed sends only its changed part (`UpdateLayeredWindowIndirect`, `prcDirty`). The same light: what each strip window holds, modelled from every picture Windows is given, hashed after every tick, is the same as before in five situations (a calm and a busy light at the 4K opening window, a window half off the screen, the laptop's 1280 × 720) and 0 of 8.3 million pixels differ (`tools/benchmark_halo.cpp`). The reveal's own pace still goes by what a whole halo costs (`paint_ms_` from whole paints only): a cheap partial paint does not make the light's entrance believe this PC is faster. Per tick at the 4K opening window, under Wine: a calm light 2.0 → 0.4 ms of Cue's own work and 750 → 93 thousand pixels sent (12 → 4 ms in Wine's own part); a busy one 5.4 → 3.7 ms, 1.87 → 1.59 million pixels. In the real Cue under Wine, the same session twice each: a 1080p film playing, the window's thread 501 → 159 ms a second, its poll 19.7 → 5.0 ms on average and 86 → 27 ms at the 99th percentile; a 4K HEVC film 118 → 79 ms a second.
- **the controls' background in the welcome** (the author's question, 23/11: "does the welcome let me choose controls with or without a background?" it did not: only **more › interface**): a screen between the light and the size, **controls background**, "with a background, or just the buttons over the video", with **solid** and **none** (the panel's own words) under the same scene as the other screens, the player's real bar over it: with the black backdrop, or the buttons alone with their soft shadow and the scene softened under them, as the player draws them. the choice moves between the two in the same spring as the light's, is saved at once (`ObAct::ControlsBg`, `store_.controls_free`) and the size screen after it shows the bar the way it was chosen. ← → choose, Enter goes on; four dots. of three drawings the author chose the one that keeps the other screens' look (A, without the size screen's menu; 23/11). `onboarding_test`, `i18n_layout_test`.
- **up next at a film's end**: the notice counted in words ("Up next in 8s", the number changing every second). it now says **Up next** and a thin line under the words runs out with the film's time left, as the line of **skip intro** does: still while paused, twice as fast at 2×, gone with reduced motion; the episode starts as the line ends, 10 s as before, and a click still goes at once. when the next episode does not start by itself the notice is as it was. the line is drawn on the notice's own kept layer (`next_line_`): the words are not made again each frame. `next_count_test`.
- **a song into the mini player** (the author: "a animação de entrar no miniplayer de música ficou meio travada e feia", with a screen recording of 23/11, 30 frames a second, two entries, read frame by frame): the bar went and nothing moved for 100 ms (the picture's pixels at 4K are too small to see); the flight's first frame showed the full player squeezed into the card (the engine draws the card's composition a frame or two after the window's new size: the cover up and small, back in place the next frame, in both entries); the full player's room vanished at once around the card, whose pixels were its own size magnified with it (from 11 to 24 px on the screen in one frame). Now (of two drawn from his recording, the author's choice, A): the start is shorter (0.08 s, was 0.12); a frame or two before the window changes, the engine is asked once for its picture of the window (`screenshot-raw window`: what it draws there, the controls already gone; the switch waits for it, 0.12 s at most, then flies without it), and that picture, held over the flight in a click-through layered window with the window's round corners (`StillLayer`, `flight_ghost.cpp`), scales with the card so the two covers stay one, opaque for 40 ms (the card's late frames under it) and gone at 0.22 s: the room gathers into the card; the card's pixels start the size the full player's were on the screen and get smaller as it comes sharp. The live card flies as before (`FlightGhost`, now kept under the copy). Films and the way out are unchanged. The picture is scaled in one pass with whole pixels (2.4 ms at the 4K opening window, less as it shrinks; Windows' own copy for the layer on top); cue.log says how long the engine took to give it. (A first version copied the screen with GDI: on the author's PC, his recording of 12:09, the copy was a few frames old and brought back the bar and the title the start had just taken away, for the first fifth of a second. The flight itself was already smooth there: the largest change between two frames 15 against 45 before, no frame shown twice, one frame still at the start instead of three.)
- **the home's settings in a smaller window** (the author's screenshots of 23/11, 12:44): the panel rises from its line while there is room, and in a shorter or narrower window stands beside it or, wider with its picture beside the rows, above it: over the list, which showed in pieces round it ("continue" and "recent" cut under it, the end of a name beside it). The list now steps out while the panel stands over any of it (the fade it already comes in with at the start, 0.12 s out, 0.16 s back) and comes back when the panel leaves it or closes (`HomeView::cover_list`); where the panel stands clear of it, as in a large window, it stays. The player's Settings over a film was checked at the same sizes: on its bar's right edge, above it, the picture beside the rows in a short window, as before. `home_settings_test` (160 windows: the list gone whole wherever the panel stands over it, 105 of them, and back after), `home_partial_test`.

## 1.4 — 2026-11-17

- **music, five shapes** (`PlayView::cmode_`, `App::music_frame_for`, `core/ui_scale.h`): **micro** (a square window under 300 px at 100%, 220 at least: the cover is the window; with the pointer a 0.55 veil, large ⏮ ⏸ ⏭ in whole pixels, title and time, the timeline on the foot's edge; without it the cover, a 4-bar equalizer and a thin progress line; kept square while resizing), **strip** (under 120 px tall and 3× as wide: a small cover, title and artist, ⏮ ⏸ ⏭), **compact** (the old cover frame: the cover in the middle, the timeline along its foot, ⏮ ⏸ ⏭), **wide and short** (cover and wings on the left; words, timeline and transport beside it; `kWideArtH` 124: the pixel goes down a step until the column fits) and **tall** (cover on top, the title on up to two lines, the queue with the current song marked, the controls at the foot). the controls keep the interface's normal size (`music_small_scale`); small windows have no backdrop behind the controls; no cover tilt in micro, strip and compact; micro and strip have no list. `tools/audit_music.cpp` (44 windows × list open/closed × short/long title × 4 sizes × 4 scales × 8 languages: ink outside the window, layers over one another, words over the cover, a cut cover, jumps), `music_header_fit_test`, `adaptive_bar_test`.
- music: the bar at the window's foot without a backdrop folds by its own measures (prev/next 36 from the middle, right buttons 25 apart, the volume from 24; it counted the film's 30 and 22: at 100%, **larger**, 960 × 520 the list's "≡4" sat over **next**); its volume line is the film's 49 art px (it was held at 30), going down to 30 with the rest when room runs out. micro: a button's tip sits right above it (a bar that fills the window had no "outside" and put it past the edge); the cover and the controls' veil are measured from the window's pixels (at half scales they were 1–2 px short).
- **the film's bar, after the mockup** (`film_bar_`): `kFilmDockH` 41, `kFilmTimelineY` 31, the bar 7% of the height above the edge (14 art px at least), ⏪ ⏩ 27 art px from pause; pause in cells of 1.4 art px, ⏪ ⏩ ⏮ ⏭ in 1.2, rounded to whole screen pixels. ⏪ ⏸ ⏩ and the times white; speed and the right-hand buttons quiet grey, white under the pointer; on (subtitles, loop, list) lit; the volume as before (orange above 100%). `controls_revision_test`, `blur_cloud_test`, `free_controls_test`.
- **keyboard notices** (`flash_kind_`): space shows the bar's play/pause glyph in the middle, ▶↔⏸ in 0.14 s; ← → "◀◀ 5 s" / "5 s ▶▶" at the edge, 5% in (14 art px at least), presses within 0.6 s add up, shift 30 s; the bar's ⏪ ⏩ show "15 s" the same way; ↑ ↓ and the wheel a 10-block meter at the right edge (orange above 100%). no box: white with the controls' soft shadow; same timings. play/pause pressed on the bar with the pointer shows nothing; songs show none (the bar shows it). `music_notices_test`, `bar_click_sign_test`.
- **speed in one click**: a click on **1×** cycles 1 → 1.25 → 1.5 → 2 → 0.5 → 1 (from a speed off the cycle, the next one up); right-click or shift+enter opens the full menu; one physical click is one step, never full screen. the number rolls 8 art px in whole steps (0.18 s; down when slower), clipped to the row; instant with reduced motion. `[` `]` `\` are read as characters, so they work without a click on the video. `speed_cycle_test`.
- **time left**: with both times on the bar the left one is the time played and a click on the right one swaps length ↔ −left (player, music, mini player); one time alone switches as before. `time_left_test`.
- **skip intro** (`core/skip_parts`, `core/intro_match`, `win/sound_parts`): chapters named as an opening, ending, preview or recap (8 languages and common tags); otherwise the longest sound in common between two episodes (`Cue.exe --sound-print`: 8 kHz, 32 bits every 32 ms, idle priority, background mode, in a job that dies with Cue; the opening in the first 5.5 min, the ending in the last 4.5, 15 to 180 s). only an episode (another one in the folder), 8 min or longer, on the PC's own disks; starts 8 s after opening; never on 2 threads or less, software rendering, or battery saver/under 20%. the offer: the menus' black plate with ▶▶| at the bottom right, 8 s with a counting line, Enter skips; picture and sound dim 0.16 s and come back 0.24 s (cut with reduced motion); right size in full screen; leaves in 0.2 s when clicked. on the phone a card with the PC's words, a tap skips. never skips by itself. `skip_parts_test`, `intro_match_test`, `skip_plate_test`, `remote_skip_test`, `remote_skip_browser.cjs`.
- **from the start**: the resume notice stays 3.2 s (it was 1.1) and waits under the pointer; pointed at, it turns into |◀ **from the start** at the same width; a click (or Home while it shows) goes to 0:00 through the skip's dim. videos under 10 min keep no resume point (still marked watched). `resume_notice_test`, `logic_test`.
- **ambient light** (`core/light_timing.h`, `core/light_flow.h`, `ui/ambient_reveal.h`, `atmosphere` `LightBreath`, OKLab): the same samples as before, none more; a change is mixed in OKLab without greying and runs at a steady pace; it comes in spreading from the window's edge (opening a film, back from minimised, out of full screen, turned on) and draws in going out (closing in 0.15 s, turned off, full screen). minimising hides it at once, before Windows' animation (no trail). Cue measures a paint of the halo: from 6 ms the spread runs at 15 steps/s, from 14 ms (and with software rendering) only the opacity moves; during a reveal the 1 ms clock is asked for. reduced motion: only the opacity. `tools/benchmark_reveal.cpp`, `tools/ambient_measure.sh`.
- mini player: the film's pause and ⏪ ⏩ in the player's cells (1.4, 1.2); menus breathe (rows of 18 art px) where they fit; the top row of icons on the rows' icon column, with equal air above and below; the subtitle size control 2 art px lower. icons: back to the normal window = a 9 × 7 frame filled; back to the home = a 2 px chevron (also in the menus' titles).
- **settings on the home**: a **settings** line under **open a file** (also on first use) opens the player's own panel anchored to it, with **video ›**, **music ›**, **interface ›**, **language ›**, **about Cue ›** and **show pictures**. `home_settings_test`. the panel's switch rows change with every click (**show pictures**, **chapters**: the row kept its state from when the panel opened); **show pictures** swaps with its animation under the panel (only the list's band is drawn). `home_covers_switch_test`, `chapters_switch_test`.
- phone: the film's chapters (2 or more, at most 250, names cut at 80 bytes), only when chapters are on in the PC. `remote_test`, `remote_chapters_browser.cjs`.
- the taskbar thumbnail's buttons are black with Windows' light theme (`SystemUsesLightTheme`) and white with the dark one, switching with the theme.
- opening: several files in the open dialog; an Explorer selection of several + Enter becomes the queue (deliveries within 0.6 s are one selection); a file from Explorer while a song plays with its list open plays at once; a folder from the command line goes through Cue's list (name order, the file's title, next works). with no video Cue opens centred at the default size; esc goes home at the default size, centred. the window no longer goes back and forth when a film changes, nor jumps at the end of its animation; a black cover grows with the window going home, so nothing is left behind it.
- **slow disks**: a file on an external drive reads 20 s ahead (`demuxer-readahead-secs`, inside the 32 MiB already allowed): no 1.95 s stop after a pause while the drive wakes. the UI thread no longer asks the disk: the home's picture check, the recent pictures (read from the kept copy first), the window's shape from the header (0.3 s at most: a sleeping drive 2645 → 349 ms), "is it a folder?" (a dying disk: ~20 s → 156 ms), the queue's "does it exist?", the cover's size and date (`cover_cache_test`), saving a frame, the sound parts, Ctrl+V of a path, the phone's folder names. the latest choice wins over a slow answer. `tools/slow-disk/`.
- `SetErrorMode(SEM_FAILCRITICALERRORS)` in Cue itself (no "no disk in the drive" box); out of memory in a window message is written to `cue.log`. the iris shader and `input.conf` are written beside and swapped (all or nothing: a full disk no longer empties them). `write_whole_file_test`.
- a click on the video no longer gives the keyboard focus to the engine's window: on Windows, destroying it with the focus in it held Cue while the UI thread waited for the engine (confirmed on Windows with `focusdeadlock.exe`).
- lighter: minimised or covered with a film playing, the engine's time is asked 4×/s instead of observed (Wine: 26.3 → 10.7 messages/s on the UI thread); a film playing with no ambient light and nothing moving polls 10/s (30.3 → 10.0). the sound device is reopened when the engine loses it (headphones out or in, up to 4 tries), not between two songs (the engine closes and reopens it then).
- a .mp4 that is really an MPEG-TS seeks back like any file (`demuxer-seekable-cache`, absolute targets for the arrows). **about**: "code" is now "GitHub". in French the subtitle style's unavailable outline says "pas avec un fond", and the reason may run over the values' column: no menu cuts its words (`audit_menus`, 1,472 menus).
- fixes: a button under a pointer at rest lights up when the bar comes back (`hover_at_rest_test`); **clear queue** no longer makes the bar slide aside and back; the **i** tips and the song's title no longer vanish at the large sizes while resizing; the music's up next list no longer closes when skipping from the bar.
- **.ogg**, **.oga** and **.opus**, checked against the engine (`ogg_engine_test`, with real Vorbis, Opus and FLAC-in-Ogg songs and a Theora film): all three play, and the cover kept in their tags (METADATA_BLOCK_PICTURE) is the music's picture. the cover of a FLAC song inside Ogg (.oga) is now read by Cue too, for the home's list and the phone (its tags are FLAC blocks, not Vorbis comments: it had no picture); so is the song's cover in an Ogg that starts with another stream (a Skeleton). an **.ogg that holds a film** (Theora) is a film for Cue, not a song: the engine played it as a film already, but the home listed it as a song (no frame, no **continue**), and it opened from the start; its first 8 KB say what it is (only on this PC's own disks, never a file kept in the cloud; kept per file). `ogg_kind_test`, `cover_art_test`.
- **show pictures** on or off moves only the right column's contents: the column starts on the same left edge in both (the list of words started 4% of the composition further right, the rule of the old list), so the titles stay where they are; and it starts at the same height in both (where the taller of the two puts it: in a short window or at a large scale, each centred itself on its own height, and the top moved: 25 px at 1280 × 720 and 250%); the eyes and **open a file** never moved. `home_continue_test` checks the left edge and the top on 9 windows and 6 scales, with and without a **continue**.
- panels, menus, cards and switches at a half pixel (1.5, 2.5 px per art px: 100% and 150% at the medium size): their border, corners and the switch's outline are the same width all round (one whole pixel at 1.5, two at 2.5). laid cell by cell, a border was 2 px on the left and top and 1 on the right and bottom, and the switch's outline thicker on the left. whole scales draw as before, to the pixel. `raster_test`.
- drawing: a full-window clear or fill writes four pixels at a time, and a picture laid over another (the lights, the pictures' soft edges) is blended four at a time where it allows it: the same pixels, a quarter less time for the home at 4K (3.05 → 2.34 ms a frame; with the pointer on the one to continue, 2.92 → 1.85), the welcome 17 to 21% less, what's new 15 to 24% less (`tools/benchmark_redesign.cpp`, portable, no GPU). `raster_test` compares them with one pixel at a time.
- a song's opening, measured where it is felt: in its first moments (until 1.5 s after it plays), when anything holds the window for 25 ms or more, `cue.log` says what and when ("song open: the window waited 40ms on a frame at +350ms"); with `Cue.exe --log`, every step of 12 ms or more and each slow engine event by name.
- HDR films' previews, the home's frame and the ambient light are in their real colours: the preview helper reads an HDR10 (PQ) or HLG film's frame at 16 bits and tone maps it itself (the signal to light, BT.2020 to BT.709, HLG's system gamma as BT.2100 says, a gentle roll-off above the SDR white), where it read the PQ or HLG signal as if it were SDR: against the same picture in SDR, measured with the shipped engine, HDR10 went from 56% less saturation and another accent colour to 4% less and the same accent; HLG from 41% less to 25% less, the same accent. two tables per transfer, made once (0.1 ms a 320 × 180 frame); SDR films are read as before. (the engine's quick colour conversion gave every other row of a 16-bit frame the wrong colours: an HDR film's frames use bicubic.) the engine itself is unchanged. `hdr_preview_test`, `hdr_engine_test` against the engine.
- a song opening no longer holds the window for 70 ms at times (two of five songs in a person's `cue.log`): the artist for the home's list was read from the engine as the file loaded, a read that waits for the engine's own thread, busy opening the sound right then; it is asked for now and taken when it comes. so is what `cue.log`'s "video …" line says (codec, pixel format): its four reads, a moment after a song or film starts, waited for the engine too (40 to 63 ms in the same log). `cue.log` (with `--log`) also says when a song's sound is set up, when its cover's picture is ready, and which part of the poll takes the time.
- the pixel transitions (full screen in and out, a song coming in): in big blocks, the last block at the right and at the foot, cut by the picture's edge, took its colour from beyond the picture (its outermost pixel, the darkest of the room) and showed as a black band for a moment; each block now takes the colour of the middle of what is seen of it.
- music, the pixel transitions (full screen in and out, a song coming in): the window around the picture, where it stops short of the window (under and beside it), stayed lit in the room's colour while the picture went grey and dark: a band at the foot and the right for a moment. it now greys and darkens with the picture.
- the home's pictures: a film's is never asked for past its middle (a clip of a few seconds was asked for after its end), and a film with no picture where it was asked is tried once more at its start; when the preview helper goes in the middle of one, the others go on at once (they waited for the home to be left and opened again). `recents_view_test`.
- a recent iPhone's video (.MOV: HEVC 10-bit, HLG with Dolby Vision 8.4, AAC and a second sound in Apple Positional Audio) did not open: its two sounds, with no language, looked like a recording in parts and were mixed, and the engine has no decoder for the spatial one, so the whole file failed ("could not open"). Cue reads the engine's decoders once: a track it cannot play is not offered (the audio menu, the phone) and never mixed, also when a mix was chosen for the file before; the film opens with its AAC sound, as other players do.
- **load audio track**: the added sound is found also when the engine spells its file another way (a short name, a network path: it was added but never chosen, with no word said); a sound the engine cannot decode is said ("could not load the sound") instead of being chosen and heard as silence; a file with several sounds gives its first.
- a song waiting for its cover (the engine held at its first moment) is let go at once when the player closes to the home, instead of at the end of its wait.
- the home has a **continue**: the latest film, episode or long audio you started (10 s or more) and did not finish, even with songs or a quick look at another file opened after it, on top with its picture twice as large (128 × 72 where the column has room, 96 × 54 in a smaller one), its progress along the picture's foot, its title and what is left beside it, and a soft light behind it in the picture's own colours (made once per picture and size: about 8 ms at worst, at 4K with the largest interface). songs never go there; they start over. **recent** (now in lowercase) holds three more under it, newest first, without repeating it. in a short window it leaves fewer rows to **recent**. `home_continue_test`.
- **…** > **show pictures** (on by default): turned off, the home is the list of words it was, up to six entries, with no **continue** and no pictures read or made. kept between starts. switching, the right column goes out where it is (0.16 s) and the other comes in rising 4 px (0.26 s, 0.08 s later); the eyes and **open a file** stay still. instant with reduced motion.
- the welcome, drawn again: one grid for its three screens (picture, title, line, choice and footer in the same places). screen 1: larger eyes lit blue and amber over a lit line with its reflection, the title typed (from 0.7 s, 45 ms a letter) and "video and music player" after it. from 1 to 2 the eyes close, their light goes out and the window's real glow lights in the scene's colours. screen 2's switch turns that glow on and off (at the light's default strength, 15%, so it is what the person will get; the saved strength is not touched), drawn inside the window when it is maximised, the switch in the scene's colour. screen 3: the player's controls over the scene at each size, with their **…** menu open above them (speed, chapters, mini player: the words and rows make the size plain, the bar alone changed little from one to the next), changing with a 0.18 s cross-fade in whole pixels; the screen around them stays still, so the choices never move under the pointer, and the home behind already has the size chosen. pages slide 28 px without passing their place, the words leaving gone before the new ones come. the footer sits under the choice, on the picture's edges: **continue** / **start** on a plate 18 px tall, the installer's and the menus' rows (96 at least, the same width for both), **back** / **skip** as words, the page marks between them; it stays still while the pages change. the welcome's pixel is the home's medium one, a half step larger (×1.25); its picture keeps its size. **start** (and Esc on screens 2 and 3) darkens the screen in 0.22 s and opens the home through the film's iris (0.36 s). the scene changes mood every 5 s. the glow's shape is made while screen 1 rests (it was made in the middle of the slide to screen 2, the stutter there), from a table instead of a square root and an exponential per pixel (films' glow too). the glow no longer flickers on screen 2: the light of a film coming back to the home and the welcome set it in turns. `onboarding_test` (8 languages, 4 sizes, 10 windows).
- what's new, drawn again: happy eyes (^ ^) with the welcome's light, six pixel stars around them blinking slowly, a larger title and the version on a white stamp. three equal cards (black, thin border, stepped corners, a line of colour on top), side by side or in a column, their pictures drawn with Cue's own art (nothing from your files). it comes in once, in 2.6 s (stars flying out of the eyes, the title falling letter by letter, the stamp, the cards rising one after another and each picture playing once), then rests. a card under the pointer rises 2 px, lights in its colour and plays its picture again; poking the eyes throws sparks (34 at most). at rest it draws only when a star changes (82 draws in 10 s instead of 300): the window that shows what's new and the phone pairing asks before drawing again. at 4K about 4.4 ms a frame coming in, 3.7 ms after. everything in place, still, with reduced motion. `news_view_test`.
- one panel for settings and its pages, subtitles, style, up next, chapters and file info: one width (what the widest needs in the language in use, 204 px of art at least, up to 223 in Russian), the right edge at the end of the control bar, 4 px above it (under it when the bar is dragged to the top). panels and menus are black with a thin border and stepped corners, every row of one height; labels white, values grey, what is unavailable dark grey. the film's colour (with a floor so it never vanishes on a dark film) marks only a switch turned on; sliders are white or grey. when the window is short, a panel brings its rows closer before its pixel gets smaller. audio, speed and ··· still open over their button, the right-click menu at the pointer; the shortcuts sheet stays centred. **file info** opens at the video's top right (under the bar when the bar is at the top).
- one switch everywhere (the welcome, the panels, the mini player, music): a track with stepped corners, a black knob and a tick when on; off, the track is an outline and the knob grey. it moves in whole pixels. the values on the right end on the switches' and arrows' line.
- a subtitle under an open panel dims to 28% (text, back and outline) in 0.16 s, and comes back in 0.24 s when the panel closes, instead of hiding under it; it keeps its place. not for the right-click menu, nor for picture subtitles or ASS kept in its own style (the engine does not colour those). only the visible steps go to the engine (about a dozen a fade), nothing between two lines, and font and position are not sent again. a frame saved with a panel open has the subtitle at full colour. `subtitle_dim_test`.
- subtitle style: **restore** left the subtitle menu for the style's footer, on the right beside **use as default**, and turns into **undo** right after; it no longer moves the subtitle. the sample is drawn by Windows in the real font (Omni, Clean or Readable) with the chosen opacity, back or outline and spacing, twice as large and brought down so small letters are smooth, about 17% larger than before, over a darker scene; it is drawn again only when something changes (the pixel font if Windows cannot). changed values are white, not in the film's colour, centred in the column of **default**.
- loop, shuffle, subtitles and mute: turned on, the button's colour fades in with a short flash of light, without moving; the dot or the "1" fades in and out.
- the installer, a little larger and with every stroke the same width: its pixel is always a whole one (2 px per art px at 100% and 125% display scale, 3 at 150% and 175%, 4 at 200%, 5 at 250%), with its art drawn more compactly (356 × 208 art px: the eyes' panel 144 wide instead of 168, margins of 24 instead of 28, the eyes a little smaller), so its window is 712 × 416 at 100% and 1068 × 624 at 175% (it was 784 × 472 in 1.3; 1.5 px per art px, tried during this release, left it too small and mixed 1 and 2 px strokes). `i18n_layout_test` checks its words and buttons at 100, 125, 150, 175, 200 and 250% in every language.
- songs open sooner: the cover is read already reduced by Windows (a half, a quarter or an eighth of a JPEG) for the black-bars check, the mini player's card and the lock screen; other formats are read as before. a song waiting for its cover no longer holds the window: the wait (90 ms at most) runs on a timer, and `cue.log` notes "song waited X ms for its cover". a large cover gets a small copy (512 px JPEG) for the mini player's card. the music view opens on a spring.
- the home's pictures come in with the list when Cue starts, instead of one by one over their stand-ins. the list waits for the pictures already on disk (at most 0.2 s), and the engine is loaded only after them: mapping its DLL holds Windows' loader lock, which kept the pictures' reader (and the window) waiting, for seconds on a cold start. a picture that takes longer still fades in alone. a song's cover is kept the first time it is read (a small JPEG of at most 96 px, one per recent entry, deleted with it) and read again from the song only when the file changes: the next start reads the small picture instead of the cover inside the file. measured in Wine from a cold disk cache: the list and all its pictures in 20 to 36 ms after the first paint (before, the stand-ins first, then each picture fading in).
- "saiu do forno" (what's new) tells 1.4: the home with pictures, chapters, and lighter and faster, once, to people who update from 1.3.x.
- the welcome has three screens: "vem mais coisa por aí" (what is coming) is gone. the phone remote it announced has arrived, and the rest is not close enough to promise. interface size is now the last screen, with **começar**.
- a film opened from Explorer with Cue closed opens in its own shape: the window was made in the home's 16:9, drew the home for a moment, then reshaped itself to the film's (with a frame of nothing in between on some PCs). the film's shape is now read from its file's header before the window is first shown (a few small reads of an MKV/WebM's Tracks or an MP4/MOV's video track, only from this PC's own disks and never from a file kept in the cloud), and the home is not drawn at all: the window's first picture is the film's black. other formats (TS, AVI) open as before, without the home; the engine's measure corrects a header that said something else. `media_header_test`, and in the real Cue under Wine (2.39:1 MKV, 9:16 MP4).
- phone remote: « on a song goes to the song before again. the page stepped through its own copy of the queue, loaded once: from the third song, « went to the second and then asked for the second again, which the PC took as play/pause (the song paused); at other times it did nothing or went to the wrong song, and on a film in up-next mode « could do nothing. the page now asks the PC for its previous file (`prev`), the one P opens there, shuffle included, as » already asked for the next. found with the real Cue under Wine; `remote_side_buttons_browser.cjs`, `remote_test`.
- phone remote: music has two modes on the wheel, time and volume (its « and » already step songs, and the whole list is in **up next** below); films keep up next. in volume mode « and » are − and +, 5% a press (0 to 125%, like the ring), for films and music.
- timeline previews come back sooner and cost less: the preview helper answers a second of the timeline that lands on a keyframe it already decoded with that picture instead of decoding it again, knowing it from its own answers and from the film's index (Matroska Cues, MP4 sync samples, used once the engine has agreed with it twice). HEVC keyframes decode with their rows shared out (slice threading), 18% faster. with the real helper under Wine: the same pictures and times for every request; a 30 s sweep over a 4K HEVC film decoded 0 to 4 pictures instead of 30 (6.0 s to under 0.1 s); hovering the same way in the real Cue showed 2.7 times as many pictures with the helper busy 2.2 s instead of 7.2 s. `keyframe_index_test`.
- a film's picture opens with its first frame. the window took the film's shape from what the file says only when the engine named how the film is turned, which it does only for a turned film (a phone video): every other film waited for its first frame, 60 ms, then the 0.26 s glide, and opened about 0.38 s later (measured in Wine with the shipped engine: 367 to 391 ms; now 0). `media_geometry_test`.
- a film whose data runs out long before its end (a USB stick pulled out, a network share gone, a download that never finished, a cloud file that failed to arrive) keeps its place and does not start the next episode; it used to count as finished and start over next time. its end is its last 3% (30 s at least). songs keep the old rule. `episode_advance_test`.
- the room's light and the accent take a film's colours as often as the film allows: a film with a keyframe every ten seconds (x264's default) made the preview helper decode a quarter of a core for the whole film; now it works a tenth of the time at most (at the longest once every 15 s), and light films keep the usual pace. measured in Wine: 12.0 s of decoding in 52 s of such a film before, 6.6 s now. `colour_pace_test`.
- nothing to do, Cue wakes less: a paused film with its controls away 4 times a second instead of 30 (back at once on a pointer, a key, the engine or the phone); the home in view with the pointer still 10 times a second after 3 s; the home entirely behind the window in front 4 times a second, its eyes no longer following (and drawing) a pointer nobody can see them follow. measured in Wine: 30.3 → 4.0, 30.3 → 10.4, and no eye frames behind another window instead of 30 a second. `poll_pace_test`.
- the home draws again only the eyes' corner of the window when nothing else changed: at 4K a frame of the eyes following the pointer cost 8.5 to 11.5 ms (the whole window cleared, drawn and compared) and now about 0.4 ms, the same pixels. `home_partial_test` (32,400 frames of random sessions, each identical to a whole new frame), `benchmark_frames`.
- the preview helper kept from a film goes after a minute on the home with nothing to do; the next film starts it again, as the first one does. `helper_rest_test`.
- the phone remote's server, on with no phone, sleeps until a phone connects (it woke twice a second); turning the remote off no longer holds the window up to half a second (measured in Wine: 8 to 429 ms before, 1 to 2 ms now). `remote_idle_test`.
- a song kept only in the cloud (OneDrive "online only") is no longer read for its cover by the phone browsing its folder or by the "up next" list: that brought the whole song down. the home already did this. `system_events_test`.
- full screen covers its monitor again after the screens change at the same scale (another resolution, a monitor unplugged); only a change of scale did it before.
- going to sleep writes where the film is (a battery that ran out in the night lost up to five minutes of it), only when the place changed.
- the home's recent list shows each file's picture. a film shows a small frame (160 × 90 at most, about 2 KB) of where it was left, taken by Cue's own preview helper (the timeline's, already running after a film: no second process): at the nearest keyframe, below normal priority, one file at a time, on the home only, and handed back to the player the moment a file opens. the film just left goes first and at once (its picture is there as the home comes back); the others wait 1 s with the home on screen, and while the pointer is on an entry (a click there opens a file; at most 3 s). a picture on its way when a file opens is dropped on the spot (the helper is ended, so it reads and decodes nothing more), and asked again the next time. only files on the PC's own disks get a picture taken: not from the network, a disc, or a file kept only in the cloud (OneDrive would download all of it), which keep their stand-in; for a cloud song the cover is not read from its tags either. nothing is ever taken from the engine that plays, and nothing happens on pause or while playing. a frame older than the film's last opening is taken again; a film that was never watched gets one from a tenth in. frames live in `%APPDATA%\tinypeep\Cue\thumbs`, named by a hash of the path, one per recent entry and deleted with it (all of them with **clear recent**). songs, podcasts and books show their cover (tags or a picture beside them; else the one the helper reads, once) whole and square, on the left of the picture's place; a song's record peeks out from behind it (pixel grooves, two soft reflections, a label in the cover's most vivid colour), and under the pointer slides out a few pixels more, turning as it goes. a file with no picture gets a stand-in in the phone remote's pixel family, always the same for the same file: a little landscape for a film, a note for a song, a microphone for long audio, a book for an audiobook.
- each entry says only what helps: its title without what is only technical in brackets (**(audio)**, **(320 Kbps)**, **[1080p x265]**) and, for a song, without its artist in front (**Jane Remover - Music Baby** becomes **Music Baby**); under it, on one line, what it is and what is left: the episode (**S01E04 · 53 min left**), the artist for a song, the chapter for a book (**chapter 4 of 19**), or **watched** for one seen to its end. no "when" any more, and nothing on the right. an entry with nothing under its title has it in the middle. the title rule is careful: a bracket goes only when every word in it is technical, the artist only when it is the whole first part; `recents_view_test`. the progress lies along the foot of the picture. at rest a picture is a touch darker so the words lead; under the pointer (or the keyboard's focus) it comes up to full light and a small play sign rises into it. a picture that arrives late fades in over its stand-in.
- **clear recent** no longer drops the list at once: the menu goes at the click, the entries leave one after another from the top (each fading as it drifts a few pixels right, 35 ms apart), the eyes follow them down and blink once they are gone, then **Recent** glides to its new place and "nothing here yet" fades in. about 0.7 s in all; immediate with reduced motion.
- opening a file from Explorer with Cue closed: the recent files' check and their pictures wait for the home, and a file opening puts off the pictures not yet read, so neither competes with the film for the disk. **clear recent** draws the list's last look into the window's spare buffer (about 7 ms instead of 23 ms at 4K at the click).
- **load audio track**: a sound longer than the film (a dub with longer credits, another cut) no longer keeps the film going on its last frame with the clock past its length (00:20 of 00:12): the film ends at its own end. the same file chosen twice is selected in the list instead of being added again (the menu showed "dub, dub"). `audio_add_test`, `tracks_engine_test` against the engine.
- **load audio track**: the film may end while the file dialog is open (the next episode starts); the chosen file is no longer added to the film that came after. a new file starts without the last film's chapters (they were shown until the engine reported the new list).
- the list fits the window: 48 × 27 px pictures where there is room, 32 × 18 in a smaller window, and in a narrow one the list without pictures as before. the pictures are scaled once per size (box average from the kept frame, so they are sharp at any display scale) and their corners cut like the rest of the interface.
- long audio is come back to where it was left: 20 minutes or longer (a podcast, a talk, a book) resumes like a film, with its progress on the home; songs still start over. `.m4b` audiobooks are recognised as audio (and offered by **open file**); a file with chapters remembers the one it was left in.
- `home_thumbs_test` (sizes per window, fade-in, rest and hover light, tiles, stand-ins, 168 window/scale cases), `recents_view_test` (kinds, how long ago in calendar days, picture names), `store_io_test` (artist and chapters kept), and `recent_thumbs_win_test` under Wine (JPEG written, read back, black frames refused, pruned with the list).
- a film's own audio file (a dub, a commentary) can be added to its tracks: **…** > **load audio track** for a film with a single sound, or from the audio menu. it is chosen with the usual soft switch and keeps the film's original track beside it.
- phone remote: a paired phone no longer sends its credential after pairing. it answers a fresh challenge on each connection, and its folder, thumbnail, cover, queue and preview requests are signed by a session key that is derived on both sides and never sent; each request is accepted once. credentials are sealed with DPAPI on the PC. phones paired with 1.3.2 stay paired, and a 1.3.2 page left open on a phone reloads into the new one. based on pull request #20 by omnizs38 (review in SECURITY.md).
- pairing codes are drawn without bias; codes, proofs and signatures are compared in constant time.
- updates (GitHub edition) are fetched only from github.com, api.github.com and GitHub's download hosts; redirects are followed one at a time and checked.
- fades over the whole window (the home coming back from a film, the phone pairing screen, what's new) cost a fraction of what they did: on a 4K window a home fade frame takes about 6 ms instead of about 24 ms, so it no longer drops frames. the same pixels as before, bit for bit.
- the settings backup (`state.json.bak`) is refreshed again on Windows: the copy failed every time an unchanged state was saved, which also wrote a line to `cue.log`.
- "up next" no longer freezes Cue in a short window. at 100% display scale, in a window under 200 px tall (a small mini player, or the smallest window with the small interface size) with one or two files in the list, its dotted "add" box was drawn with a step of 0 px and the loop never ended. found by the new random-input runs (`tools/fuzz.sh`); `queue_view_test` covers it.
- chapters: a film's chapters (MKV, MP4, M4B) break the timeline where each begins, and the timeline's preview names the chapter of that moment. **…** > **chapters** lists them with where each begins, the one playing marked; a click goes there, and a long list scrolls. **page down** / **page up** go to the next chapter or back to the start of this one (the one before within its first 3 s), with a note naming it. a file with one chapter or none looks as before. the timeline's preview names the chapter under the pointer (where a click goes), also in files with few keyframes, whose pictures come from further back. **settings** > **chapters** turns all of it off (kept between starts). `chapters_test`, and `tracks_engine_test` against the engine, through Cue's own parser.
- settings' **i** (its examples on or off): the menu glides to its new size instead of jumping, its examples fading in as it opens and out as it closes. the corner it hangs from stays still, so the **i** stays under the pointer (beside the rows, in a wide window, the menu used to be centred on the bar and jumped sideways at each click). `settings_morph_test`.
- settings is a short list of one rhythm: the film's (or the song's) settings, then **interface**, one row that names what is chosen (**medium · without background**) and opens the size and the control background a step deeper, then language and About Cue. the interface's page is a page of Settings: as wide as Settings, its groups named with their icons (**size**, **controls background**; it no longer says "interface" twice), and with the examples on, Settings' picture where Settings has it (on top, or beside in a short window), showing a size or the background as you point at it. it stays open when the window or the size changes. a choice's two pictures beside a short page sit side by side instead of crossing.
- phone remote: the wheel's centre shows a note for music and a film for a video in its time mode (a clock spoke of seconds where the side buttons step songs); the icon and its mode dots are centred together in the button. play/pause is drawn at the side buttons' size (5 px of art, as tall as « and »).
- the music note now marks **load audio track** in the menus (it had the folder of **open file**).
- times from a file that reports an absurd length are formatted without overflowing on Windows.
- tests: the portable tests also run as Windows builds under Wine (`tools/wine-tests.sh`); the phone remote's real server is driven end to end from Chromium (`tests/remote_e2e_harness.cjs`); the external audio track and chapters are checked against the shipped engine (`tests/tracks_engine_test.cpp`). `tools/fuzz.sh` runs the player, the home, the scenes, the welcome and everything the network can send the remote with random input under AddressSanitizer and UBSan.

## 1.3.2 — 2026-11-09

- the phone clock anchors before changing play/pause state, ignores opposing stale pause positions while awaiting confirmation, and starts replay from zero. unavailable gestures no longer change optimistic playback state.

- phone seeks and previews work independently of the minimized PC's animation loop. audio transitions finish without hidden shader animation, and remote file opens no longer wait for the hidden home animation.
- delayed seeks are cancelled across file changes; file shape changes made while minimized apply when the window is restored.

- returning from a portrait video to the home avoids halo geometry rebuilds during resizing and prepares recent rows before the window starts moving.

- phone remote recovers after idle, screen lock, browser suspension and network return; retries keep one active attempt and never replay old commands.
- transient pairing failures retain the unconfirmed code within its validity window. a page's replacement connection retires its older session.
- paused phone controls avoid redundant UI rebuilds; the server shares current state frames and skips unnecessary snapshot copies.

- timeline previews load on demand, reuse a bounded cache and keep their image and size stable while you move the pointer. each preview shows its actual sample time; clicks still seek precisely.
- split-screen and portrait windows keep usable controls across interface sizes and display scales. mini-player previews stay inside the window.
- repeat and shuffle keep a visible active marker, including in compact menus. repeat-one also shows a small 1.
- number keys 0–9 jump to 0–90% of a video. music, mini players, open panels and active drags keep their existing controls.
- seeking recovers when the engine rejects a request. changing files or making a precise jump clears older pending destinations.
- music titles and artists reuse their rendered text during animation. lighting reads audio levels asynchronously and discards old readings after track changes, seeks and pauses.
- cover loading uses bounded background workers and reuses current requests. failed cover jobs stop requesting animation frames; hidden players do not start card-cover prefetches.
- minimizing during a music-card turn settles the animation and keeps the selected track change.
- late screenshots from a previous video cannot replace the current windows media-card image.
- settings hints stay inside a stable panel, respect reduced motion and enter with a short animation. volume boost above 100% keeps its orange indication with either control style.


## 1.3.1 — 2026-11-06

- A click on the timeline is one exact jump. The press used to send a quick keyframe jump (meant
  for dragging) and the release the exact one, so a plain click showed the keyframe's picture for
  about a third of a second and then the right frame: a frame that skipped and came back, playing
  or paused. Keyframe previews now start only once the hand drags more than 3 px, never twice for
  the same point (Windows repeats a move at the same place); the release is still the single
  exact jump. `audio_test` (click, click with 1 and 4 px of jitter, paused and playing).
- Opening a film of another shape (2.39:1 after the home's 16:9, say): the window jumped about 70%
  of its way to the film's shape in one frame and eased the rest. The glide starts while the
  engine opens the file, and the window's thread can wait on it a few frames; on a wall clock that
  wait became a jump. The glide's clock now pauses through a stall (a gap over 2.5 frames moves its
  start forward), so the window goes on from where it was. Going home uses the same glide.
  `core/glide_clock.h`, `glide_clock_test`.
- A film's subtitles wait for its picture: the engine draws them after the shader, so the line
  sat over the black window before the film, moved when the window took the film's shape, and
  only then did the iris open behind it. They are held while the film opens (the person's choice
  kept, the menus show it) and come in when the iris is half open; songs, reduced motion and a
  file that never opens are untouched (`release_open_subs`).
- The welcome (and the home) after maximizing: two "skip" buttons. Windows repaints only the strip
  a bigger window uncovers and keeps the old pixels elsewhere; the welcome's frame drawn there then
  stood for the whole screen, so the next frames saw nothing to change and the old "skip" stayed.
  A new size now repaints the whole window.

## 1.3 — 2026-11-06

- Esc to the home: the controls and subtitles go on the next frame and the picture closes in the
  same pixel iris that opens it (0.22 s, from just inside the corners, also from a half-open
  opening iris) while the sound fades out under the person's volume; only then does the engine
  stop, behind black, and the home comes in. Before, the frame froze while the engine stopped,
  went black and the home popped in. Esc again finishes at once; a file arriving meanwhile plays
  normally (gain and subtitles restored); reduced motion goes straight home. `close_iris_test`.
- Music into the mini player (and back): the flight starts from where the new composition's cover
  lies exactly over the old one (`music_cover_on_screen`), computed right after the switch from the
  new composition as it will be drawn (its words measured, its framing sent). It used to crop the
  full player into the card's shape and show the card in that crop: the cover jumped from the
  middle to the left and changed size as the flight began. (A first try held the whole window
  until the engine reported its new size: the screen recording showed the card blown up to the old
  window for two frames, the engine draws sooner than it reports.) Coming back, the room was framed
  on the card's words while they were hidden and jumped to the right size on landing: the words
  are now measured during transitions too. Films are unchanged.
- Vertical videos: the bar (and its menus, half way from the window's scale) about 15% smaller
  (`portrait_shrink`: 0.85 to the half art px below unless the one above is within a quarter, at
  least one half step from 2 px up, never under 1), whatever set it: the share of the width or
  the window's own scale, which is the larger one in wider portrait windows (4:5, 3:4); also in
  windows a little taller than wide (5:6 to 1:1). Measured 12 to 22% across sizes and scales.
  `portrait_bar_size_test`.
- Volume without a pop: the engine applies the volume to the sound as it leaves, at once, so a
  5% step (keys, wheel, the bar, the phone) cut the wave in one jump, a small click, and a dragged
  slider a row of them. The engine's volume now glides to the new place in 80 ms (smoothstep, on
  its own 8 ms timer, also with the window hidden; restarted from the current value when asked
  again); the bar shows the new place at once and the engine's reports of the steps are ignored
  until the last one. Paused or muted: set directly. `core/volume_glide.h`, `volume_glide_test`.
- Weaker PCs: Cue reads the graphics (dedicated, integrated, software) and the processor's
  threads once at start (`core/device_tier.h`, cue.log "graphics ..."). Integrated graphics get
  lighter scaling passes and 4K timed by the sound; software rendering gets the engine's fast
  scalers, no dithering, every film timed by the sound, no smoothing and the interface's pictures
  at up to 30 a second; a weak processor (4 threads or fewer) gets music's picture at 30 a second
  (same spectrum motion: analysis step and decay follow) and the film's colours sampled half as
  often. Dedicated cards are unchanged. `device_tier_test`.
- 4K films are timed by the display (`video-sync=display-resample`) like every other film,
  except on battery; beyond 4K (8K) they stay timed by the sound. Timed by the sound, the engine
  only showed the film's own frames, so everything Cue draws over a 4K film (the timeline's
  hover, the bar, the opening iris) moved at 24 per second. Chosen once in on_preloaded and never
  switched while the film plays (`clock_fixed_`: unplugging the laptop mid-film changes nothing).
- Timeline previews: the helper decodes each picture with slice threads (up to 4, half the cores,
  still at background priority) instead of one core, so 4K previews follow the pointer sooner.
- The picture's right-click menu offers the mini player for songs too (music's card).
  `context_menu_test`.
- Opening: a resumed film lands on the keyframe at or before its place (`hr-seek` off for that
  start only, back on at the first restart) instead of decoding every frame up to the exact
  second; the heavy-video clock (`video-sync`) is chosen in on_preloaded from the file's size,
  before the decoder starts, instead of being switched at the first picture; `interpolation` is
  sent only when it changes (each file sent it twice while opening).

- Less repeated work during playback: Windows media-card words are cached until the file or music tags change; opening and list animations avoid redundant shader calculation before the overlay update; matching cover decode requests reuse work through a four-entry weak cache.

- Video audio mixes are prepared before the first frame, avoiding a second audio transition during opening. Opening shader updates are bounded to one request in flight, and the iris skips video sampling outside its visible area.

- Reopening a video with multiple audio tracks enabled uses the fullscreen-style pixel fade while restoring the mix.

- Subtitle choices in the full and mini player are sent even when the last observed track
  still matches the new choice. Rapid A/B/A clicks keep the last choice, stale replies cannot
  overwrite it, and the menu reconciles with the actual engine result when the command ends.
  Audio-refresh suppression is cleared for manual choices and new files; visibility changes
  during a transition are kept when the subtitles return.

- The cover stands in the middle of the music's picture (x 700): a roomy window's picture reaches
  as far on both sides of it, so the room's light is the same left and right (it was a lit band
  on the right and the window's colour on the left). The room's light gained a wash over the whole
  room (a wide, faint glow in the cover's border colours) and the window's colour around the
  picture matches its far end (music_backdrop 0.13), so the window reads as one room of the
  cover's colours, like a blurred cover.
- Music's list beside the centred cover is as tall as its songs and stands level with the cover
  and its words (it hung from the top of the window).
- Settings is short by default: the "i" in its header shows each setting at work (the picture
  and its line), remembered (`settings_examples`). Beside the rows, the picture's column and the
  rows' now agree at half-step scales (a resize left the rows over the picture).
- The card's turn: the window draws the shadow too, cross-fading with the engine's over 0.12 s
  at the start and at the end (`cov_hide` now says how much of the engine's shadow is gone), so
  the shadow turns with the cover even while the engine draws nothing; the next cover turns in
  as soon as it is in hand, through the edge in one movement, and the covers of the songs either
  side are read ahead at the card's size a second after a song starts; the drawing thread runs
  at the highest priority.
- The news say more: the mini player for films and songs, the bar and the new music layout, the
  settings' examples.
- Wide, short windows (the split composition): the cover with its wings and the words beside it
  are centred as one group, with an even gap between them (the group sat to the left).
- The card's words: the title a size smaller (at most 1.5x) and the artist right under it.
- The film's mini player opens a short subtitles panel instead of the full one: on or off, the
  track by its arrows (round the list), and three sizes for the mini player alone (as the full
  player's, larger, largest; `mini_sub_size`), with a line that leaves the style and the sync to
  the full player.
- Music's list beside the words is laid out again when the composition moves (it kept the width
  it opened with and could pass the window's edge); the list's icon keeps a word's space before
  its count at every scale.
- Music's bar no longer jumps between songs: the app redrew the interface while it set the next
  song up, with the scene off for that moment, and the full bar took the film's place and came
  back. The scene stays as it was until the song's own is decided, and the bar now follows a
  scene change on its own (it waited for the next change of framing).
- With the bar's background, music has the film's compact bar (buttons over the timeline,
  centred low); the bar along the window's foot is for the style without background.
- The list button shows its count beside the icon, in the bar's own type a shade quieter, its
  capitals the icon's height ("99+" past that), in both bars; its slot grows with it.
- Music's list is always music's (beside the cover, in the card), empty too: it ends on its line
  that adds songs ("add tracks, or drop them here"), never the films' popover over the cover.
- The card in the spectrum-alone look shows the song's cover, drawn by Cue over the card's square
  (the cover read ahead at the card's size, with its shadow); nothing is reopened, the sound never
  stops, and back in the full player the spectrum is there. Skipping turns it like any cover.
  The whole spectrum steps out of the card there (`wing_all`), and the card has the cover look's
  room light.
- A song picked in music's list plays and the list stays open (Esc, its button or a click
  elsewhere closes it); a film's up next over the picture still closes on a pick.
- The survey's invitation: a small card on the home (Cue's eyes writing on a notepad, "help make
  Cue better?", answer / no thanks), for people who updated or a week after Cue first ran; only
  on the home, only where it covers nothing; answered or declined, never again. It opens the
  survey in the browser; Cue sends nothing.
- Shuffle for music: a button on music's bar (and in "..." when the bar is short) plays every
  song of the list once a round in a random order, never the one playing next; back is the songs
  played, newest first; songs added join the round, songs removed leave it; when a round ends a
  new one is dealt, repeat or not, so shuffle never runs out (`ShuffleDeck`, `shuffle` in
  state.json).
- A song's mini player has its own button on music's bar (and in "..."); a film keeps the menu
  on the picture (its bar is full enough). Right-click in the mini player does nothing.
- The card in the spectrum-alone look: the spectrum is kept out of the card on every path, song
  to song included (it came back behind the cover after a skip). The card's cover is the last one
  until the next is read (no black instant), and only the songs either side are read ahead, at
  the card's size, and dropped when the mini player ends.
- Clearing music's list: its rows leave top to bottom where they are, the list closes up round
  its middle (no jump of its top), and the line that adds songs fades in after them.
- Settings shows its examples by default (saved under a new name, `settings_hints`, so the old
  "off" from when they were off by default does not carry over). Too short for them on top, the
  picture goes beside the rows where the window is wide enough, then the rows close up (the
  interface one row deeper, then the groups closer), and only then the settings go alone; a new
  window or interface size decides it again (at the large sizes the examples did not come back).
  The interface's own page (Settings short of room): a size picked there that leaves room for all
  of Settings brings it back, the sizes in place (it stayed on the page).
- Settings' pictures keep inside their frame at every scale: they were measured in whole art px
  (2.5x as 2x, 4.5x as 4x), so at the half-step sizes the art filled its strip to the edge, and
  the spectrum's dots and the light crossed it.
- The credits' summary (the license reader's first page) and the installed sources note said
  1.2.3; they say 1.3, and a test now checks every version written in them.
- A song's card at the large interface sizes keeps a mini player's window, and its pixels step
  down by half art px until the card fits (`card_scale`: 250 x 130 art px at least). The title
  used to vanish (no room above the playback) and the controls climbed under the window's buttons.
- A new interface scale (a size picked in Settings, Ctrl + / Ctrl −, an edge let go, another
  screen) is laid out like a new window size (`App::rescale`/`relayout`): music's composition is
  chosen again for it (going from "maior" to "média" left the cover framed close, its words gone
  under a compact bar), the overlays are sent at once, the welcome scene and the news follow; a
  move to another screen keeps the mini player's rule; a new language frames music again.
- The smallest player window is the medium size's at every size (at "maior" a film's window could
  not get under 1280 x 720 px at 150%); a window that small steps the larger sizes down to fit.
- A song picked in music's open list: the list stays music's while the song changes (in the card
  it became the films' popover over the turning cover for a moment), and beside the cover the new
  song is framed with the list beside it (it was framed centred, the list over the cover, and
  stayed so: the first framing came before the frame was known).
- "..." folded at a large size unfolds again when a smaller size is picked; About is as wide as
  all of Settings, its picture's column included.
- Menus fit at every interface size (`panel_fit_`, `panel_room_h`): a menu that still cannot sit
  whole in the window, clear of the window's buttons and of the control bar, steps its pixels
  down by half art px. The subtitles' style has its own band (under the window's buttons and the
  back arrow, clear of the bar; it reached under them and over the bar's volume at "grande" and
  "maior"); the subtitle list and up next step down in a small window instead of opening over the
  bar; the picture's menu opened by the top edge goes under the window's buttons and the back
  arrow. `menu_fit_test`: every menu, four sizes, twelve windows.
- The mini player's button is on a film's bar too (the first to step into "..."); the mini
  player's "..." has "back to full size" by name.
- The mini players keep their pixels small enough for their window at every interface size
  (`mini_scale`: the chosen size's base scale, stepped down by half art px until a film's mini
  player has 288 x 162 art px and a song's card 250 x 130): at "grande" and "maior" the controls,
  the window's buttons and the menus were far too big for the little window, and the menus came
  out at another size than the bar. One scale for the whole mini player, its menus included
  (they may reach over its floating controls, never over its window's buttons).
- A film opens sooner and smoother: its window takes the film's shape at load, from what the
  file says (its size, `demux-par`, `demux-rotation`), while the engine starts its decoder; the
  picture opens with its first frame. It waited for the engine's first picture, 60 ms more and
  the 0.26 s glide (about 0.4 s of black), and the glide (and the engine's switch of video-sync
  for a large film) happened while the film had started. The engine's own measure, a moment
  later, changes nothing when it agrees within 0.4%. cue.log notes "picture opens (open N ms)"
  for a film and "song plays (open N ms)" for a song.
- Reliability fixes from omnizs38 (#17): a song's cover is decoded within bounds (no fallback to
  the full frame when scaling fails: a crafted cover could ask for about 1 GB; inputs over 4 GiB
  and non-positive sizes refused); the phone remote's thumbnail and cover renders wait 8 s at most
  for a free slot and are cancelled when sharing stops or changes (503 meanwhile; `remote_gate.h`,
  `remote_gate_test`); the engine's DLL is let go when it is too old and never loaded twice; the
  installer checks every destination before it moves anything (no escaping, duplicate or linked
  paths); a worker thread that cannot start is cleaned up; a failed settings save leaves no stale
  `.tmp`, and off Windows the good file is never replaced without its backup.
- A menu closed and faded lets go of its pixels (about 10 MB at 4K in two copies); it is drawn
  again when it opens.
- The ambient light turned off and on again over a paused film shows at once (the halo's
  windows stayed hidden until the next frame changed its colours).
- Shift held while the bar is dragged keeps the bar's centre on the window's middle: it moves
  only up and down and lands centred (pressed mid-drag, the bar centres at once).
- Music's room light is part of its look: always on at 30%, off only with the cover alone; the
  ambient light's switch and strength in Settings are for films.
- About Cue is a page of Settings: it opens in Settings' place, as wide, over the "..." (the
  shortcut sheet stays centred).
- The card: the artist close under the title (over the title's descenders' room when the title
  is larger), the list's line further down, closer again in a small card before it goes.
- The mini player is a quick look: no menu on the picture, no up next in a film's mini player
  (its "..." and its shortcut too), no "up next" notice in either.
- The mini player's subtitle arrows change the track: the panel set the interface's track at
  once, so the app took the pick for the current track and asked the engine for nothing.
- Home: the eyes with their line and the recent files are centred in the window as one group,
  the same air on both sides, each block's middle on the window's middle.
- Home: entries further apart, their lines and rule in the middle of their highlight, the "···"
  ending where the entries end, level with "Recentes"; its menu is the player's menu (icons,
  18 px rows, a hairline before "clear recents", the same sheet), its right edge under the "···",
  and in a short window its rows close up and it rises to fit.

- Music in a roomy window: the cover with its wings in the middle, the title (twice the type) and
  the artist (a size up) centred under it, and the bar along the window's foot, nearly edge to
  edge: the timeline across it with the time at each end, under it the volume and speed on the
  left, previous, play (larger) and next in the middle, the list, repeat, full screen and "..." on
  the right (`MusicFrame::Centre`). The list's count moved from under the artist to the list's
  button. The album's list opens beside the cover: the cover and its words glide into the left
  half, the list takes the right. Wide, short windows keep the split composition (the words beside
  the cover), with the same bar; tall and small windows keep the stacked one. The bar's background
  follows the setting.
- The song's mini player (the card): the cover low on the left, three quarters of the height, and
  one centred column beside it: the title, the artist and the list's line from the cover's top;
  previous, play and next, the timeline with the time where it ends, the volume and "..." at the
  foot, level with the cover's bottom edge (the volume's icon starts where the timeline starts,
  "..." ends where the time ends). A small card brings the words a size down rather than crowd
  the controls. With the list open, previous, play and next step down beside the volume (they
  glide there) and the list takes the column down to the timeline. No play or pause sign over the
  cover any more (the film's mini player keeps it).
- The film's mini player: two rows along its foot, with no bar behind them (the bar's background
  comes back with the full player): the volume, back 15 s, play, forward 15 s (previous and next
  with a list) and "...", then the timeline with the time at each end.
- The card's turning cover is drawn by Cue itself (`CoverTurnWindow`): a click-through window over
  the cover, its own thread, one picture per screen refresh from the clock alone, the same camera
  and rim as the engine's cover pass (`core/cover_turn.h`). The engine leaves the cover out
  meanwhile (`cov_hide`) and keeps the room and the shadow, which follows the turn. The next
  song's cover is read at the card's size while the old one turns away; it turns in once the song
  starts (or a moment after the edge), lands, and the window fades once the engine shows the same
  cover. Before, the turn could only move when the engine drew a picture, which around a song
  change it barely does: it stepped however its curves were tuned. The engine's own turn stays as
  the fallback.
- Settings in a window too short for its picture on top: the picture beside the settings, on the
  left, as tall as the column, larger (the two states one over the other), with its words under
  it. Narrow and short windows still drop it.
- Version 1.3 (it was going to be 1.2.4).

- Music's list where the words' column cannot hold it (small, tall, square and narrow windows)
  has a composition of its own instead of lying over a dimmed cover: one column centred in the
  window, a header (the cover glides down to a thumbnail on the column's left, the title and
  artist beside it), the list under it, the bar under the list; when the list is short the three
  stand together a little above the window's middle, when it is long the list takes the height.
  The wings step out under the header and the room's light goes quiet round the thumbnail.
  Closing the list glides everything back. A window too short even for that keeps the list over
  the dimmed cover. The list opens on a whole row above the song playing, never a cut one.
- The card's turn is one movement through the edge: away with an ease-in that is fastest at the
  edge (0.20 s), in with an ease-out-back that leaves the edge at that same speed, passes flat by
  about 5 degrees and lands (0.42 s), from the new song's first picture (no head start: its
  pictures come at 60 a second from the first). Edge-on is 88.5 degrees, a hair instead of a lit
  sliver hanging while the next song opens.
- Settings is grouped like a settings page, on the same black sheet as every other menu: the
  groups (the picture and its words, music's looks, the light, the interface, language and
  about) a little further apart, a hairline in the middle of the space between them, segmented
  choices on the usual quiet track. (Grey cards behind the groups were tried and dropped: the
  sheet turned muddy.)
- Back from the mini player, a song opened in it has its spectrum again at once (see the card
  below); it used to stay off until the next song.

- The cover-only picture (the cover-only look) runs at 60 pictures a
  second again. While a song plays the engine draws only when a picture comes (a redraw asked for
  in between waits for the next one), so at one or two a second the card's turning cover, the
  cover's tilt and the interface over the picture moved in jumps. Each of these pictures is a
  black frame with the cover laid on it: still far lighter than the spectrum.
- The card's turn: the old cover eases away (cubic, 0.17 s), the new one turns in on a damped
  spring that passes flat by a whisper and settles (0.46 s), a beat after the song starts.
- Music's list, wherever it opens, is the same list: two lines a song and the footer wherever
  they fit (one line a song only where they do not: a strip, a small window). Beside the words
  the composition glides to make room for it (the words' width it centres on is the list's
  column while the list is open): a short title used to leave the list no room at the window's
  edge, and it popped up. Where the words' column cannot hold it, it opens over the cover. Placed
  by the composition the window is gliding to, so it never starts in one place and jumps to the
  other. Over the cover, a short list stands in the middle of its room.
- The window's colour around the music's picture dims with the cover under the list (it stayed
  lit: a band at the picture's edge).
- Subtitles' style: three groups (the typeface; size, line spacing and letter spacing; text,
  background and outline), the typeface chooser is a track like the menus' other choices, every
  slider has a notch at Cue's own value (the handle sticks to it), and the panel breathes like the
  others. Line spacing goes down to -16 (was -10).

- "..." is the file and places to go: open, close, the phone remote and **settings >**, last.
  Settings holds everything Cue keeps between files: for music, its looks first (cover and
  spectrum, the spectrum alone or the cover alone; colour or black and white; the cover's tilt,
  each with its picture, dimmed when the look in use has nothing for it); the ambient light and its
  strength; for films, smooth motion; the interface's size and the controls' background; the
  language; and **about Cue**, at the end. Esc walks back the same way (About, then Settings, then
  "..."). A window too short for the whole panel drops the picture, then folds the interface's
  two choices into **interface >**.
- The picture's menu is the file's for music too (about the file · up next, mini player · close):
  its looks moved to Settings.
- Music's list never pops up. Beside the cover as before; in a strip, one line per song (the
  card's rows) from the words down to the bar; in the close compositions (the cover alone, or the
  words under it) it opens over the cover, which steps back into the dark (a `veil` pass), the
  words under the cover stepping out; one line per song where two lines and the footer do not fit.
- Music in a tall window kept the film's portrait bar scale (raised to fill the width) and its
  title at twice the type: both far too big. Music keeps the screen's own size, and under the
  cover (and in the card) the title is one and a half times the type at most and no wider than
  a little past the cover.
- A song's card turns its new cover in a beat (0.12 s) after the song starts: the engine holds
  redraws for 0.1 s after a start, and the turn's quick first part was lost there (a jump). The
  cover-only picture is one frame a second instead of two (the engine also holds a redraw asked
  for in the last 0.1 s before its next frame: the card's movements stalled a fifth of the time,
  now a tenth), lighter as well.
- Full screen: the black cover is painted and on screen (one composition pass) before the window
  changes size; shown and not yet painted, it was composed empty and the L still showed through.
  A pinned window rising with the switch no longer covers it.
- Settings (first round): what Cue keeps between files moves to **settings >**: the ambient light and
  its strength, smooth motion (always there now: a choice for every film, acting only where the
  film's rhythm and the screen's differ), the interface's size, the controls' background and the
  language. The row under the pointer (or the keyboard) shows itself at work in a small picture
  at the top: the light off and on round a little screen, a pan that jumps and one that glides,
  the bar at the size pointed at (before it is taken), the bar with and without its sheet, the
  language written in itself; one line under it says what the setting does. A short window gets
  the settings without the picture. The language list opened there comes back to Settings.
- The picture's menu (right-click) in three groups instead of a rule between every line: the
  picture (about the file, save frame), where it goes next (up next, mini player), and closing it,
  last and apart. Its lines breathe like the other menus when the window has room.
- Music in a wide, short window (a strip at the edge of the screen, about 2.2:1 and wider) keeps
  its words: half and half, the cover with its wings centred in the left half, the title, artist
  and list from the middle. It used to show the cover alone between two dark sides. The window
  around the music's picture now takes the room's far light in the cover's colours (the engine's
  background, and the edge pass fades into it), grey in black and white, black for films.
- The album's list is one list wherever it opens: beside the cover it has the popover's footer
  (+ files, + folder, clear), and the popover ends with the same "add tracks / or drag them here"
  line as the list beside the cover. End scrolls to that last line.
- Mini player: the flying picture had Windows 11's grey 1 px outline (every rounded popup gets
  one); it has none now, like the window itself.
- Full screen: Windows composed a frame or two of the window at its new place with its old
  contents (a black L over the desktop) while the window changed size. A black cover holds the
  screen still for that moment, and leaves as soon as the engine has drawn the new size (0.6 s
  at most).
- Opening a film: the picture opens once the window has taken the film's shape (it used to open
  while the window was still gliding to it, so the iris was drawn in the old shape, moved every
  frame and the engine drew a new size every frame: the stutter). At most 0.9 s after the first
  frame it opens anyway. A window already at the right size does not glide at all.
- The opening iris is drawn by the video shader, on the picture, in the picture's own
  proportions. It was a full-window bitmap made and sent to the engine 60 times a second (33 MB
  a frame in 4K) while the film was starting.

- The control bar fits every window: one row of controls and the timeline, always. As a window
  narrows, the bar first shortens the volume line, then hands its least needed buttons to "..."
  (speed, repeat, up next, audio, subtitles, in that order), folds the volume into its icon (a
  click opens it upward, as a column), and with a playlist lets the 15-second steps go while
  previous and next stay. Play stays centred and "..." at the right end; buttons glide to their
  new places and fade where they leave; a window held at a threshold never flickers between two
  folds. Every key keeps working. Portrait and square windows lose their old three-row bar.
- What leaves the bar waits at the top of "..." as one row of the bar's own icons, lit when on.
  In a window too short for the whole menu, its interface section folds into "interface >".
- Mini player: right-click the picture (the item has its own line, under up next) or press Ctrl+M,
  and the video goes to a small window in a corner of the screen. Its bar is play, volume (a
  click opens the column upward), the timeline and "..." (no "back to full size" row: the arrow
  in its corner is that, and the space goes to the controls); subtitles grow to
  stay readable and the controls keep a comfortable size. The whole picture moves the window, and
  so do the bar's empty places (with the pin on, the bar stays shown and covered most of a small
  window, so a drag there was dead; the pin is only "above other windows"),
  and it stays where it is let go (kept whole on the screen); let go right beside a corner and it
  glides into it (within 40 px at 100%, so a window let go near an edge stays put). Windows' Snap never resizes it while it moves. It stays above other windows
  when its pin is on (remembered for the next time). Esc brings the normal window back (a second
  Esc goes home). Full screen (F, a double-click) and the shortcuts sheet (?) belong to the full
  player: the mini player ignores them. The ambient light rests while the window is
  small. The next file keeps the mini window where it is. The flight is one continuous
  movement: the picture breaks into Cue's pixels where it is (0.12 s, the controls stepping
  aside), then a live picture of the window (a DWM thumbnail, composed by Windows on the graphics
  card, the film still playing in it) shrinks from the window's place into the corner, landing a
  hair past its place and settling (0.46 s), sharpening out of the pixels; the window itself is
  already there, out of sight, at its new size, and shows where the picture lands. Coming back,
  the picture opens out from the mini player to the old place and size (maximized too, 0.40 s,
  no overshoot past it). The window changes size once, out of sight (changing it on every frame
  of the flight left the engine's picture a frame behind: black edges, a cut picture, worse with
  4K), and the picture is always cropped to its own shape, never stretched. Where Windows gives
  no thumbnail, the flight is the plain one (out of sight for 80 ms, then a spring into the
  corner). A film's mini
  player shows the time on each side of its timeline when it has room. In the mini player the
  arrow at the top-left is "back to full size" (an expand arrow; home is a step further), the
  cover does not tilt under the pointer, and a song's list opens in the card's column, scrolled to the song playing, the words stepping
  aside for it. The card's list has its own rows, made for its narrow column: one line per song at
  the card's type size (the artist line's size), a small cover, the title and the artist dimmed
  beside it ("Artist - Title" file names are read as such; labels at a title's end such as
  "(audio)", "[Official Video]" or "(320 Kbps)" are left out there), the song playing lit with
  its play or pause mark on its cover. About three songs show at once, readable (the full list's
  two-line rows, shrunk to fit, came out smaller than the card's words). A song change in the card
  turns the cover over: it turns away edge-on about its upright axis as the song breathes out
  (0.15 s), the next song opens while it is edge-on, and as it plays its cover turns in from the
  other side, settling with a little overshoot (0.42 s); the words step out with the old cover and
  the next ones slide in. The cover's shadow narrows as it turns, and the room's light fills the
  place it uncovers from all four sides (the light borrowed from one side made a hard cross). The
  sound is never held: the old song fades for those 0.15 s, the new one starts at its full level.
  The card never shows the spectrum (its wings are masked, also through a song change, where it
  used to show for a moment with a black room and the whole scene small); a song opened in the
  card keeps the person's look underneath, so back in the full player its spectrum is there at
  once (it used to stay off on that song until the next). A song that
  follows keeps the card (it used to fall back to the wide composition and its spectrum). A song's mini player is
  its own card: the cover on the left, the title, artist and list at the top of the column
  beside it, and at its foot the timeline over volume · previous · play · next · "...", with the
  song's light behind (the spectrum's wings step out, drawn away by the graphics card; the sound
  is never touched). The mini player keeps its shape when an edge is dragged, and stays a mini
  player: a film's long side between 480 and 800 px at 100% (540 to start), a song's card between
  440 and 640 (480 to start). The card's cover starts under the window's top strip, clear of the
  back arrow. Leaving gives back the window's place,
  size and pin. A window made very small becomes the mini player's bar on its own.
- A song opening after a song (in the card or the full player) no longer flashes the last song's
  bare picture while the engine reads the next: the passes over it (the card's mask on the
  spectrum, the room's light, the cover) and its framing stay as they were (the framing is the
  engine's own zoom and pan now, set by every file as the engine reads it, a film back to none),
  and the room's light keeps its colours and crosses to the new cover's in 0.45 s instead of going
  black and fading in again.
- The mini player's menu and list keep the interface's own size after the window is moved or
  resized, and after a size chosen in the menu (they dropped to the small window's scale: on a
  150% screen, 2 instead of 2.5, about a fifth smaller than the card's words).
- While something plays, Windows never slows Cue down for not being the window in front (a mini
  player beside other work, a film on a second screen); at home Windows decides again. The
  scene's colour samples for a film in the mini player (no ambient light there) are taken every
  4 s instead of every 0.9 s.
- Super resolution: on a PC with an NVIDIA RTX card and "RTX Video Super Resolution" turned on in
  NVIDIA's app (that switch decides; Cue has none), a film smaller than the screen is upscaled by
  the driver, decided as the film opens (no pause), never on battery. Only films up to 1080p:
  1440p and 4K are left as they are. When Cue cannot read that switch, it leaves the picture as
  it is.
- Smooth motion: films whose frames do not land evenly on the screen's refreshes (24 fps on a
  60 Hz screen) blend frames at their changes, no judder on pans and no "soap opera" frames. Off by
  default (the effect is subtle by design); "smooth motion" in "..." appears only for such films,
  and cue.log says when it is on. A film with it on is timed by the display whatever its size (the
  engine ignores the blend otherwise, which is why it did nothing on 4K films). Never on battery.
- Music in square windows keeps its title and artist, under the cover, and the spectrum's wings
  always fit inside the window (the cover is a little smaller in narrow windows instead).
- Small and portrait music windows get a compact bar: previous, play, next, the timeline, volume
  and "..." (full screen and repeat wait there).
- The wide music composition is back to its original place (the cover 406 px in, the words from
  1262): moving it further in pushed long titles to the window's edge, and the picture was let
  stop short of the right edge (a black fade beside the title where the light should be). The
  picture now always covers the window; close framings of a wide, short window let the cover sit
  up to 10% right of the middle instead of leaving a dark band on the left.
- Music framed close (a small window, a portrait one, and a song's mini player) is one
  composition: the cover, its title, artist and list under it (when there is room), and the bar
  right under them, its timeline above previous · play · next, all of it centred a little above
  the window's middle, the bar centred on the cover and staying up (it is part of the picture).
  No more hole between the words and a bar pinned to the window's floor. Its size is the
  screen's standard one (what the wide composition shows): a small window, whose own scale
  shrinks, gets it back; a bigger one never gets more.
- Music framed close (a small or tall window) no longer leaves a dark band along one side: the
  cover sits further into the scene's picture, so the picture reaches the window's left edge, and
  in very wide, short windows the cover moves a little right of the middle instead.
- A song that follows a song keeps the window exactly as the person sized it.
- The wide composition is centred on what is there, from the wings to the end of the title as it
  is drawn (it was centred on the picture, so a long title ran to the window's edge while the
  left stayed empty); the picture may stop up to 7% short of the right edge for it, fading there.
  It glides to its new place when the next song's title is longer or shorter.
- The bar no longer stays off-centre when its width changes in place (a song's framing changing).
- The bar "without background" can be moved too: drag it from an empty place between its
  controls (a click there is still a click on the picture).
- In a narrow window (a phone video), dragging the bar can only centre it: left, centre and right
  are a few pixels apart there, and a corner chosen there threw the bar to the side once the
  window was widened.
- A jump in the sound (a click on the timeline, the arrows, the 15-second steps) no longer pops:
  the sound breathes out in 16 ms, jumps and breathes back in over 50 ms (the engine's gain,
  under the person's volume). The sound keeps 0.25 s ready (the engine's default is 0.2): every
  jump first fills that much, and the music's picture for it, so at 0.75 s it stalled.
- The light around the window: a resize takes it away at once (its old frame no longer stays
  behind as an outline) and it comes back for the new size when the edge is let go; moving the
  window keeps it, moving with it. A window dragged partly past the screen's edge and back keeps
  its whole halo: the halo's shape is made for the whole window once per size, and only what
  falls on a screen (any of them: the halo reaches onto a monitor beside) is sent to Windows;
  coming back into view, the part that was off screen is cut from that shape at once (it used to
  come back without that side, cut on a straight line in the middle of the screen, until the drag
  ended or the window was let go).
- A playing window stops shrinking where the player still looks right: 320 x 180 px of art for a
  film (below that the bar covered most of the picture), 260 x 220 for a song. The small window
  to watch beside other work is the mini player.
- Fewer writes: where a film is playing is saved every 5 minutes (it was every minute), and when
  it is paused, stopped or closed; a song's place is never saved. The colour samples for the
  light around the window are taken every 1.5 s, and only while that light shows (every 4 s
  otherwise): the preview helper used 40% of a core on a 4K film doing it every 0.9 s.
- Cue's folder moves from `%APPDATA%\tinyoffice\Cue` to `%APPDATA%\tinypeep\Cue`, the studio's
  name: the running Cue renames it once, at its first start, everything inside coming along (if
  something holds a file there, the old folder stays in use and the move waits for the next start).
  The uninstaller removes both. The names Windows knows Cue by (file associations, the
  single-window handoff, the update's handoff) do not change, so the default player and updates
  carry on.
- state.json is swapped in with one Windows call that keeps the previous file as the backup (a
  rename: one write less each time), and waits up to two seconds for an antivirus or indexer
  holding the file (it gave up after 0.3 s: "could not save state").
- cue.log names a film's codec and pixel format beside how it is decoded (the graphics card or
  the processor), so a film decoded by the processor can be explained.
- cue.log writes far less: routine steps only with --log, lines reach the disk together (once a
  minute, or at once for a failure), the file stays under 256 KB (the older half as cue.log.1,
  was 1 MB each) and a log older than 5 days is cleared when Cue starts. The engine's own
  warnings about the sound or picture falling behind are noted (a dozen per file at most).
- Music never stumbles when the window comes back from the taskbar: back at the same size,
  nothing is rebuilt (the engine's window is not resized and the overlays stay), and the sound
  keeps 0.75 s ready instead of 0.2 s, so a hiccup on the picture's side never reaches the ear.
  Volume stays instant (it is applied as the sound leaves).
- What's new in 1.3 opens once on the home screen.

## 1.2.3 — 2026-11-03

- Music is lighter to draw all the time: the room around the cover (its soft light) is no longer
  a full-size picture the processor scales 60 times a second. The music's picture is the cover and
  its wings on black, padded from a few pixels, and the soft light is drawn by the graphics card,
  centred on the cover in the colours of its own border (the old light was the whole cover
  blurred and stretched, so its bright parts glowed off to one side). About a fifth less work for
  the processor with cover + spectrum.
- A third music look, **cover only**, the lightest: the cover and its still light, no spectrum and
  no light show, two pictures a second.
- The cover's tilt under the pointer is a choice in the song's right-click menu (on by default).
- Changing the look no longer cuts the sound: it breathes out with the picture and back in after
  the song reopens, through the engine's own gain (the volume you set is never touched).
- Minimizing and restoring Cue no longer shakes playback (music or film): nothing in the engine's
  sound or picture is rebuilt any more when the window goes to the taskbar and back. Minimized,
  Cue's own poll runs 4 times a second instead of 30.
- A song always starts from its first sample (the engine no longer trims the start of the sound to
  meet the picture's first frame, which the cover alone, at two pictures a second, could delay).
- Portrait and square windows: the control bar stays big, the menus, the subtitle list and the
  shortcut sheet take a size half way between it and the window's own, and up next is exactly as
  wide as the bar in a portrait window.
- A song opens faster: its cover is read once (one read of the file, one small decode) for the
  picture's crop, the light's colours and Windows' media card, instead of three times, starting
  the moment the song is chosen. The last few songs' covers are kept in memory, never on disk, so
  going back to one is instant. The room's light fades in faster (0.3 s).
- A click that brings an inactive Cue window forward only wakes it (the controls appear); it no
  longer pauses. The next click pauses as always; a button on the control bar acts on that first
  click, and a double click is still full screen.
- The timeline's preview follows the pointer closely (it glided a little behind) and appears a
  touch sooner.
- The subtitle moves with the control bar: it starts rising or settling on the same frame the
  bar appears or leaves, and lands with it (a long way takes a little longer, never a jump). A
  new line that appears as the bar leaves is placed straight where it belongs, instead of
  sliding down from above.
- Up next, without a list of your own, offers only the next episode of the same series (by episode
  number, or the same name with the next number). A film no longer offers whatever file sits next
  to it in the folder (a song in Downloads, another film). Music still brings its folder's songs.
- A film's place is written to disk at most once a minute while it plays, instead of every 10
  seconds (pausing, closing, the end and Windows shutting down still save it at once).
- Windows' media card shows a film's picture without writing anything to disk: the frame is taken
  in memory (the engine no longer encodes a full-size JPEG into the temporary folder, which could
  also nudge playback), shrunk at once and turned into the card's small picture on a worker.
- The playing file's folder is read on a worker (one listing with the attributes Windows already
  returns, not a look-up per file): a network share, a sleeping disk or a Downloads folder of
  thousands of files never freezes the window or its animations; up next and a song's album
  appear as soon as it is read.
- The hand that moves the subtitle is about as tall as Windows' arrow (it was drawn the full size
  of the cursor's box, about twice the arrow).
- The installer (from omni38's pull request #13): an update is written to a staging folder beside
  the installed files and swapped in by renaming, with rollback if anything fails, so an
  interrupted update leaves the previous version whole; renames are retried for a moment when an
  antivirus holds a fresh file; folders left by an interrupted update are removed without ever
  following a link out of them; a damaged installer can no longer be mistaken for the
  uninstaller. The same number of bytes is written as before.
- Playing several audio tracks at once is remembered for the file again, and Windows' media card
  shows the right play / pause state after it comes back (also omni38's).

## 1.2.2 — 2026-11-03

- Music in black and white (issue #11): a second choice in the song's right-click menu, beside
  cover + spectrum and spectrum only: colour (the default) or black and white. The spectrum and
  the light turn to their own greys (each colour keeps its brightness) while the cover keeps its
  colours, also tilted under the pointer; the colour drains away or comes back in 0.3 s, without
  reopening the song. Saved for all music; films are never touched.
- Keyboard shortcuts (issue #12): ? opens a sheet with every key Cue answers to, in four groups
  (playback, subtitles, files and up next, window); ? again or Esc closes it. Two columns where
  the window is wide enough; in a small window its rows close up and it gets a little smaller,
  so it is always whole and clear of the window's buttons. About has a link to it, and a
  button's name now says its key, a shade dimmer (full screen  f).
- A maximized window stays maximized when the next file or song opens, or when going back home
  (issue #9): the new file's shape becomes the place the window restores to, as full screen
  already did.
- Up next never opens up under the window's own buttons (pin, minimize, maximize, close), in a
  window of any size (issue #10). Menus and the shortcut sheet keep clear of them too.
- Music: a cover that is a video's frame boxed in black bars (common in songs taken from video
  sites) is shown without the bars on the computer too, and its light is the picture's, not
  the bars'. The bars are found in the background while the song opens.
- Music: the spectrum's fading dots let the light behind them through instead of turning into
  dark holes over a bright cover, so the wings stay whole on white covers.
- Repeat (l), next and previous (n, p), the subtitle menu (c) and always on top (Ctrl+T) work
  after a click on the picture too (the engine's window had the keyboard and did not pass
  them on).
- A square window (1:1 video) gets bigger controls: the bar is raised until it fills about two
  thirds of the width (a share that follows the chosen interface size), easing in from 4:3, so
  it is not lost under a tall picture. 16:9 and 4:3 windows are unchanged.
- Changing the interface language redraws every word at once: the song's "N tracks", up next at
  the end of a song and the home's recent list ("25 min left", "3 episodes") kept the old
  language until they were touched.
- Thanks to DetroNot74 (@DetroNot74 on GitHub) for the reports and ideas behind this version.

## 1.2.1 — 2026-11-02

- Music: with ambient lighting on, a light show plays inside the window: a soft light around
  the cover and pools in the window's corners, in the cover's colours, that breathe in and
  out on a slow cycle (deeper and a little quicker when the music is full, shallow in quiet
  passages), follow the song's body, keep only a trace of each beat and turn round at a
  chorus; the spectrum's dots glow softly into the room as they rise, in their own colours,
  and take the cover's colour beside them (only the dots: a bright cover's own light around
  them is no longer tinted into dark patches). With the spectrum alone,
  the light sits behind it, round, and its dots take the light's colours. It never covers the cover or the words, rests while paused, and keeps to a slow
  breath when Windows asks for less motion. The halo outside the window stays the films'.
- Music: a window taller or wider than 16:9 is filled by the scene and its light (no more
  black bars above and below, where the light stopped on a straight line); where it cannot
  reach (very wide windows) it fades softly into the black. A long title ends with "..." at
  the window's edge, and when the interface changes size at the end of a resize the cover
  glides to its place.
- Closing: saving and the engine's end happen out of sight, after Windows' closing animation,
  and Cue opened again right after closing starts at once instead of waiting for the closing
  one to finish. Settings are saved even while another program reads the file for a moment
  (a few short retries), so the place in a film is not lost on closing.
- The subtitle menu and up next open over their buttons, like the audio, speed and "..."
  menus (centred on the button, or stopped at the bar's edge), instead of in the middle of the
  bar or pushed to the window's side.
- Starting the timeline previews' helper no longer shows Windows' "working in background"
  pointer for a few seconds after opening Cue.
- Phone: the wheel's outer ring follows the song's time again after a song is opened from the
  phone's folders or on the computer (it stayed on the old song's place in the queue). It shows
  the place in the queue only in up-next mode.
- Phone: on short phones nothing lands on the title any more. A short note (+15 s, a mode,
  the next episode) takes the title's row for a moment; the film's preview box and a song's
  record and offset shrink with the stage and stay above it; the place a turn of the wheel
  went to is no longer announced on top (the time under the bar says it), and a song skipped
  to no longer flashes its file name before its title.
- Phone: a song's cover made of a video frame boxed in black bars (common in songs taken from
  video sites) is shown without the bars.
- DV camcorder files (`.dv`, `.dif`) and `.divx` files are offered in Open, in Explorer's
  Open with and Default apps, and in folders on the phone.
- Music: switching between cover + spectrum and spectrum only is quicker: the song keeps
  playing while the picture goes out, comes back where it was without a second search, and
  the pixel transition is shorter.
- Lock screen and the volume flyout: Windows' media card shows what plays (a song's title,
  artist and cover; a film's name as people say it, "Twin Peaks · S01E03", with a still of
  it), its timeline, and previous / play-pause / next.
- The phone's pairing screen on the computer glows in a song's cover colour.
- Phone: songs show their title and artist (as the computer does) instead of the file name.
- Phone: turning the wheel on a song turns its cover into a pixel record that spins with the
  thumb and turns back upright on release.
- Phone: the time on the right of the bar is what is left or the whole length (a tap
  switches, remembered for films and songs); "ends at" is gone.
- Home: the seven-click surprises are now Christmas ones: first snow (some of it lands on the
  eyes), a Santa hat, and a string of lights.
- Music: a click on the scene no longer pauses; it brings the controls back. Pause with
  the bar's button, the space bar, a media key, the taskbar or the phone. A double click
  is still full screen; films keep click to pause.
- A folder dropped on the window brings its media: into the open list, or as a new list
  that starts playing (one folder at a time, not recursive).
- Music with its own cover: choosing another audio track, or mixing tracks, opens the
  song again at the same moment instead of rebuilding its picture mid-song; a remembered
  mix is part of the picture from the start.
- Phone: the click wheel's up next mode shows a song's cover while it is picked.
- Music: the control bar rests like a film's once the pointer is still, and comes back
  with any movement; a song without a picture keeps it.
- Music: the look choice in the right-click menu is two icons at the end of its row;
  the row names the look that is on, or the one under the pointer.
- Music: after a seek the bar stays where it was sent instead of jumping back to the
  old time while the engine restarts the picture.
- A queued file that is gone (deleted, moved, a drive unplugged) is skipped with a
  short note instead of being waited on; one that fails to open is skipped too (three
  in a row at most).
- The taskbar preview's buttons stay while the next file opens instead of vanishing and
  coming back.
- Phone: songs show their covers in the up next sheet and in the folders. Cue reads the
  picture embedded in the song (MP3, FLAC, M4A, Ogg and Opus) or one beside it (the song's
  own `.jpg`, then cover/folder/front), so covers that Windows Explorer does not show
  appear too; a queued song shows its cover wherever it lives. Its picture is square.
- Phone: the click wheel's centre icon (the check, the folder, the mode icons) sits in
  the middle of the button.
- What's new on the home is per version line: 1.2.1 does not bring 1.2's news back.

## 1.2 — 2026-11-02

- Give Up next a permanent control-bar button beside repeat, in wide and narrow
  layouts; repeat no longer disappears while a queue exists. Remove the duplicate
  entry from the … menu (right-click and Q still open it).
- Anchor the Up next panel to its button: the panel's list icon sits over the
  control bar's icon, about ten rows in wide windows and a compact scale in
  smaller ones, always clear of the controls.
- Add a previous-file button beside Play while a queue is active
  (previous · −15 · play · +15 · next) and the **P** shortcut. Previous and next
  stay in place and are dimmed at the ends of the queue.
- Rework the Up next panel: title and count on top, **+ files · + folder · clear
  queue** in a footer under the list, names without extensions, a **next** caption
  on the following entry, dimmed played entries, and an empty state that invites
  dropping files.
- Make queue motion follow Cue's motion primitives: eased hover on every control,
  a lifted drag row with a pixel shadow and a spring-driven landing outline,
  removals that slide toward their × button, highlighted additions that scroll
  into view, and thumbnails that appear in pixel steps.
- Space the control bar on one rhythm: 22 art px between icons of a group and
  32 between groups, centre to centre; playback controls share the beat.
- Replace the audio waveform with a mirrored pixel spectrum visualization: bass in
  the middle, fast rise and slow fall, on the interface's dot grid. It only draws
  the sound; the audible branch is untouched and no equalizer is applied.
- Redraw the application icon: the tile fills the icon box with a visible rim and
  a larger pixel play mark, so it holds its size on dark taskbars.
  `tools/gen_icon.py` regenerates `res/cue.ico`.
- Rebuild the what's-new screen around three items: Up next as the headline card
  with an animated queue icon, three new languages (a bubble whose letter changes
  script), and fixes and improvements, with a single **continue** button.
- Show contacts in About as one row of three pixel icons (LinkedIn, GitHub,
  e-mail) over a caption that reads *contact* and names the icon in use; when no mail app answers the e-mail
  link, the address is copied to the clipboard. **licenses** becomes **credits &
  licenses** and its reader opens with the acknowledgments (`docs/THANKS.md`).
- Tint the Up next button with the film's colour while the queue has entries,
  like **CC** with subtitles on (the separate marker pixel is gone).
- Recompose the control bar in three zones on one rhythm: volume and speed,
  playback centred on the bar, and one even row of secondary buttons. Lighter
  previous/next glyphs that match the 15-second ones, and a new Up next icon (a
  play mark over two lines).
- Home: a living Recent list. Each entry has the title and what is left, a quiet
  line with the episode (*S18E15 · 3 episodes*) or the kind of file, and a progress
  rule; episodes of one show become one entry that opens the latest. The home's
  composition is about 8% larger.
- Home: the ··· menu gains icons and a rule before **clear recent**, unfolds and
  folds with a short fade, eases its hover, and closes on any click outside it.
- Size the interface by the window's area as well as its width, so 4:3 and square
  video get the controls of a comparable 16:9 window.
- Phone: music never shows the end-of-file card over the face, and the time-mode
  card shows only the time (no frame or picture request) while the face steps back.
- Context menu: a rule above **up next**, like the other entries. A right click on
  the control bar no longer opens it.
- With a menu open, another button of the bar closes the menu and acts in the same
  click; entering or leaving full screen takes an open menu along on the first frame.
- … menu: section names carry icons on the icon column (interface size, control
  background), with even spacing around the segmented tracks.
- Phone: time steps on the wheel follow the file's length, so songs are no longer
  crossed in a few detents.
- Phone: a picked queue item without a picture (audio, or video outside the shared
  folders) shows its icon instead of an empty frame.
- Regroup the … menu in four parts (file, light, appearance, places) with
  language beside remote control and About; segmented choices sit in a quiet
  track aligned with the labels. In the subtitle style panel, values get their
  own column, **make default** sits under a rule on the labels' column, and the
  font names have more room.
- Light the corners of the ambient glow under Windows 11's rounded window
  corners, which left a dark wedge at each corner.
- In short, wide windows, open menus beside the control bar when there is no
  room above it, and lift About above the bar instead of covering it.
- Incorporate a community review of the Russian translation (pull request #3),
  keeping the wording of features added in this version.
- Render the queue panel about three times faster while scrolling (scaled
  thumbnails and the panel background are cached instead of redrawn per pixel).
- Starting a queue from a folder that contains the playing file no longer lists
  that file twice.
- Phone: one **+ add** entry point with +/✓ badges on files, a count of what was
  added, **+ add this folder**, and **done** back to the queue at its end.
- Phone: rows have a drag zone on the left and a × on the right; the secondary
  menu is gone. **clear queue** animates at once, top to bottom.
- Phone: the wheel gains an **up next** mode (previous/next file on the side
  buttons, the ring walks the queue and plays on release), shown by mode dots
  under the center icon. The off-center next-file button is removed.
- Music with a cover plays as a scene: the cover on the left with the spectrum as two
  wings tinted by the cover, the title and artist to its right, and a soft light in the
  cover's colours that swells with the music. The window frames that one picture with
  the engine's zoom and pan, live while an edge is dragged and without touching the
  sound: all of it in wide windows, the cover with the words under it in portrait
  windows, the cover and its wings alone in small ones; an album's next song keeps the
  window's size. Missing
  metadata falls back to the file name. The spectrum runs at 60 fps and ends cleanly
  (no solid wings when a song finishes). The cover leans away from the pointer (a GPU
  pass, idle when nothing moves). Right-click to choose **cover + spectrum** or
  **spectrum only**; the choice is kept.
- Music: *up next* drops in at the top in a song's last 12 seconds instead of sitting
  under the cover; the film's end-of-file card and its thumbnail are not used for music.
- Music: the control bar shows previous track · play · next track (no 15-second steps)
  and the subtitles button only when the song has lyrics, on a narrower bar that eases
  back to a film's width when a video follows. A song opened on its own brings its
  folder: the album becomes the queue, in name order, so previous, next and auto-advance
  follow the tracks.
- Music: "N tracks" under the artist opens the album's list beside the cover (square
  covers, a Cue tile for songs without one); its last line adds songs, by a click or by
  dragging them in (the list opens by itself while songs are dragged over the window,
  invites the drop and adds them to its end). Portrait and small windows open it as the
  usual popover.
- Music: songs without a cover wear Cue's music tile in **cover + spectrum**;
  **spectrum only** stands where the cover stands, with title, artist and album beside it
  and the same list. The album opens even when the path the song was opened with is
  spelled differently from the folder's listing, and one unreadable file no longer stops
  the folder scan.
- Music: switching between **cover + spectrum** and **spectrum only** opens the song again at the same moment behind the pixel
  transition, instead of rebuilding the engine's graph mid-song. Fixes the look switch
  skipping to the next song, or leaving the song silent with an empty cover frame.
- Music: a new song comes in through the pixels (big blocks resolving to its picture)
  and its title slides in; the wings' dot grid is drawn once instead of on every
  picture (about a quarter less work per frame).
- Repeat has two modes when there is a list: the whole list (the plain lit icon) and
  just this one (a small 1 beside the icon). Without a list it is on and off as before.
- The picture's menu never offers to save a frame of a song, even between two songs.
- While another app's full-screen window covers Cue (a game) or Cue is on another
  virtual desktop, the interface stops drawing, the cover's shader pass rests and a
  film is presented once per frame instead of at the display's rate; all of it returns
  as soon as Cue is in view. Playback never changes.
- Phone: with music, the song's cover is the face (its colour becomes the glow), the
  side buttons go to the previous and next song instead of ±15 s, and the time row shows
  the song's length instead of when it ends.
- The taskbar buttons' words are looked up once per language instead of on every poll.
- Music never resumes from where it stopped; it starts from the beginning. No timeline
  previews are decoded for music. Full screen uses the same transition as video.
- Previous, play/pause and next buttons under Cue's preview in the Windows taskbar;
  the media key for the previous track goes to the previous file of a queue.
- Music files get their own icon in Explorer (the Cue tile with a note) and type name;
  video files keep Cue's icon. Cue registers under **Settings → Default apps**, where
  each type is listed with its own icon.
- Phone: follow the computer's interface language; an open page reloads once
  when it changes, staying paired.
- Phone: sheets crossfade with the remote when opening and closing; closing now
  animates. Hide the end-of-episode card and its check in up next mode and until
  the new file reports its duration.
- Phone: fix a tile that blinked when another one was selected; retune motion
  (lighter press scale, one gentle spring, shorter distances and staggers, a
  stepped trail on the wheel's position dot).
- Save frames directly in `Pictures\Cue`. Existing `Pictures\Cue\Frames`
  folders are left untouched.
- Separate the compact dock's speed and More hit areas, which overlapped by
  two pixels. Remove six translation strings no longer used.

- Redesign the phone queue with authenticated on-demand thumbnails, drag reorder
  and short reduced-motion-aware transitions.
  Retain keyed rows and bound preview/exit resources for large queues.
- Use a dedicated phone browser sheet when adding media, with folder busy/result
  feedback, cancellation on clear and an explanation for folders with no direct media.
- Refine queue add/remove/clear feedback, bounded staggered exits, animated panel
  contraction and interrupted reopening; hide zero/single title counts and use
  a subtle dock marker without a numeral.
- Constrain the subtitle menu to the window, with a virtualized scroll area,
  pinned controls, selected-track reveal, ellipsis and full keyboard navigation.
  Preserve fractional native wheel input and improve region/title/forced/SDH
  naming without discarding long metadata.

- Redesign Up next as a complete scrollable list with on-demand video thumbnails,
  a now-playing row, drag reorder, edge scrolling and animated insertion gaps.
  Add keyboard toolbar navigation and append drops while the queue is open.
  Thumbnail memory stays bounded to 32 small images; no disk cache is created.

- Keep subtitle reading size consistent between 16:9 and wider windows at the
  same width. Preserve saved sizes, portrait behavior, original ASS and bitmap
  tracks; align drag/clearance geometry with the compensated text.

- Add a session Up next queue for audio/video, folders, reordering and removal,
  integrated with existing next-episode behavior and the phone remote.
- Use one reversible trajectory for control-bar entrance/exit; resolve subtitle
  clearance from actual layout with cached measurements and faster settling.
- Add Russian, German and Japanese across the application, installer and remote,
  including Russian plural rules and translated About labels.
- Keep timeline thumbnails on demand in the existing 12 MiB / 256-entry RAM LRU;
  no persistent thumbnail cache or speculative scan.
- Check for updates every three days, at most once automatically per session.
- Clean public documentation; explain original attribution, derivative branding
  and build identity without modifying the GPL or adding license restrictions.
- Remove failed downloads immediately, clean stale Cue update folders after seven days, and rotate the normal log at about 1 MiB with one backup.

## 1.1.1

### Final 1.1 polish

- The next file lives on the card at the end of the video, on the phone and on **N** (or the keyboard's media "next" key). The duplicate "Next episode" / "Up next" entry in the ⋯ menu is gone.
- Phone folders: the arrow beside the title goes one folder up and only appears when there is a folder above; a separate × leaves the folders from anywhere. With several shared folders, the top of one goes back to their list.
- Phone menus: an arrow beside each title goes one step back (a value to the subtitles list, the subtitles to the menu, the menu to the player).
- The phone remote no longer zooms on a quick double tap; fast taps on + and − all count.
- Embedded subtitles stay in sync at every speed: they are timed by the engine on the video's own clock (measured at 1×, 2× and 3× with zero drift).

### Next-file preview and series boundaries

- Show the destination filename and a small asynchronous thumbnail in the player's next card.
- Match normalized series title as well as season/episode; never automatically continue a different or unidentified show.
- Keep unrelated files as manual Up next suggestions, with matching labels in the player and phone.


### Episode handoff fix

- Preserve the next filename when opening it; `open` owns its argument before resetting discovery state.
- Capture automatic destinations across EOF/END_FILE/idle events, consume them once, and clear cancelled/stale requests.
- Reject empty open requests without disturbing playback.

### Remote layout and playback follow-up

- Enlarge portrait pairing independently of the playback dock scale; wrap folder actions.
- Prioritize Escape for the pairing overlay, preserve early cancellation and return keyboard focus on close.
- Add an exit timer fallback and avoid synchronous drag handoff to the player window.
- Keep system keyboard volume/mute separate from Cue's internal volume.
- Add Next episode to the player menu and a compact, cancellable countdown in the last 10 playback seconds; automatically continue numbered episodes at EOF, respecting loop and the end-of-episode sleep timer.
- Make the phone timeline fill follow the dragged position; dragging the active wheel dot seeks continuously while other wheel gestures retain detents.

All remote, memory and disk improvements are consolidated in this release.

### Stability and input handling

- Move preview pipe writes off the UI thread into a bounded, replaceable command queue.
- Give preview workers shared ownership of their process/pipe state; release stale posted frames on shutdown.
- Restrict child handle inheritance and require successful kill-on-close job assignment.
- Bound remote lifecycle events and keep disconnects from delaying remote shutdown.
- Make file-worker cleanup exception safe and acquire Winsock ownership before thread launch.
- Bound settings reads/JSON nodes and validate numeric conversions before casting; reject implausible saved window geometry.
- See [Additional stability review](STABILITY.md) for validation and remaining limits.

### Disk and RAM

- Generate timeline previews on demand instead of scanning distant timestamps in the background after a hover.
- Bound timeline pixel storage to 12 MiB / 256 entries with LRU eviction and capacity-based accounting.
- Keep colour-only samples transient while preserving ambient-light timing and sampling quality.
- Skip unchanged position/settings writes, preserve recovery-copy refresh and reuse identical blur-shader files.
- Exclude temporary build/sync leftovers from the installer.
- Add cache/real-filesystem I/O regressions and an optional read-only Windows resource probe. See [Disk and RAM review](RESOURCES.md) for scope and tradeoffs.

### Memory lifecycle

- Fix DIB/DC ownership when pairing/news windows resize; restore selection before deleting the bitmap.
- Release full-window scene surfaces and canvases after closing; destroy overlay windows and graphics resources explicitly.
- Give the display-pacing worker independent shared state so a late DwmFlush cannot access a destroyed owner or closed event.
- Stop caching unsupported Unicode code points. Known fallback glyphs remain cached and stable.
- Release the phone file browser’s DOM/blob URLs and abort pending requests on close; release timeline preview URLs when scrubbing ends.
- Add counted resource/allocation regressions, a Chromium memory stress test and a native Windows GDI-counter test. See [Memory review](MEMORY.md).

### Phone UI and security

- Reflow remote pairing for portrait desktop windows; wrap shared-folder chips and fit text.
- Adapt the phone remote to available width/height, browser bars and safe-area insets; keep primary targets at least 44 CSS pixels.
- Fix the folder bitmap and center icon clipping.
- Harden pairing: six digits, two-minute validity, one use, CSPRNG-only 256-bit remembered tokens, and revocation when turning the remote off. Existing phones pair again once.
- Validate Host/Origin and WebSocket handshakes; require first-message authentication and HTTP Bearer headers. Add strict input validation, script nonces, CSP and resource limits.
- Restrict file access to enabled local roots; reject special Windows paths and descendant reparse points.
- Limit listing work, worker count and lazy thumbnail requests; avoid redundant menu rebuilding and release sound nodes/object URLs.
- Require SHA-256 verification for automatic installer downloads and use unique temporary folders.
- See [Security](SECURITY.md) for remaining HTTP and platform-validation limitations.

## 1.1

The phone remote, and more.

### Highlights

- **Phone remote.** Open **… → remote control** (or **··· → remote control** on the home screen) and scan the QR code: your phone becomes a remote in its browser, nothing to install. A throwback click wheel moves through the film with a preview of where it will land; the center switches it to volume. Subtitles (on/off, timing, size, position), audio track and a sleep timer are in its menu. Browse your Videos and Downloads (or any folder you add) as a grid with thumbnails, and series move on to the next episode on their own. Phones that paired once reconnect by themselves.
- **Multiple audio tracks.** Recordings with separate tracks (like OBS: game, microphone and voice chat) can play every track at once, mixed at their own levels. Cue does it on its own when the tracks are clearly parts of one recording; anywhere else, the audio menu's **multiple tracks** lets you tick the ones you want. Remembered per file.
- **Subtitles back to default.** If a subtitle style or position gets out of hand, **CC → restore default** brings yours back in one click, and a second click undoes it.
- **Always on top.** A pin beside the window buttons (or **Ctrl+T**) keeps Cue above other windows while you work.

### Fixes and improvements

- A short **what's new** screen after updating, and a **what's new** line on the home until you close it.
- Interface sizes reworked: four even steps that always look different from each other, following Windows' scale up to 5K and 8K screens. **Ctrl + mouse wheel** changes the size, like **Ctrl +** / **Ctrl −**.
- The control bar lands exactly where its corner marks show when you drag it (a short drag no longer snaps back to the default place).
- Changing audio tracks keeps you at the same moment of the film, with a black-and-white transition while the sound switches; subtitles always come back afterwards.
- The pairing screen opens with its own animation and a soft sound; the film waits behind it, paused and in black and white.
- Lighter when idle: with the remote on and no phone connected, Cue does almost no extra work.

## 1.0

First public release. The 1.1.x beta numbers below were internal builds before it; they are older than 1.1.

- Five languages across the app, installer, and uninstaller: Brazilian Portuguese, English, Spanish, French, and Simplified Chinese. Automatic Windows display-language matching, saved manual selection, live switching, and pixel fallback glyphs.
- Native installer, shortcuts, Windows uninstall integration, and GitHub update checks every 15 days with SHA-256 download verification. (Later shortened to every three days; see 1.2.)
- Four-screen onboarding for Cue, ambient lighting, interface size, and upcoming features.
- Four adaptive interface sizes (small, medium, large, larger), with medium selected for fresh installations; consistent width/DPI scaling and a stacked vertical-video layout.
- Minimal playback controls with volume, speed, ±15-second seek, repeat, subtitles, conditional audio-track selection, and fullscreen.
- Two control styles, scene-driven ambient lighting, timeline previews, saved positions, and audio-only playback with a reactive waveform.
- Draggable subtitles with font, style, opacity, and synchronization settings; playback pauses during repositioning and resumes when appropriate.
- Shader-driven pixel fullscreen transitions, native window corners, and updated menus and input handling.

See the [user guide](GUIDE.md) for controls and the [release process](UPDATES.md) for packaging.

## Beta history

Condensed development history. Entries describe their respective builds; later versions may replace these behaviors or defaults.

| Build | Main changes |
|---|---|
| 1.1.21 beta | Subtler frameless blur cloud; reversible subtitle/control transitions; shared 60 Hz animation/upload deadlines; buffer-in-flight and reduced-motion protections. Native frame rate still requires Windows validation. |
| 1.1.20 beta | Independent subtitle return animation; window aspect ratio follows each new file; small UI temporarily became the default; revised resize targets; two-pass Gaussian blur. |
| 1.1.19 beta | Uniform white frameless controls with local blur cloud; reversible appearance transition; revised resize hit areas; reduced Win32 calls and preview sampling work. |
| 1.1.17 beta | Experimental local scene-contrast colors for all frameless controls, including timeline segments, with smoothing and hysteresis. |
| 1.1.16 beta | Scene-dominant frameless control color; removed extra luminance analysis; native border/corner adjustments. |
| 1.1.15 beta | Added saved control-background preference and frameless layout, using the existing scene analyzer. |
| 1.1.14 beta | Taller volume track/handle and larger window-button targets/icons. |
| 1.1.13 beta | Horizontal home screen without media; corrected vertical/horizontal volume proportions. |
| 1.1.12 beta | Vertical volume, speed, and More returned to the top; timeline moved to the bottom; removed permanent circular play background. |
| 1.1.11 beta | Intermediate vertical hierarchy and compact secondary controls. |
| 1.1.10 beta | Three-row vertical controls; horizontal layout and compact ±15-second icons retained. |
| 1.1.9 beta | “Cue beta” branding and Windows prerelease metadata. |
| 1.1.9 | Restored compact seek icons while retaining 15-second actions and tooltips. |
| 1.1.8 | Fullscreen/window-state fixes, vertical controls, C shortcut, playback feedback, synthesized saved-frame sound, Pictures/Cue/Frames migration, elapsed/remaining time toggle, and ambient lighting enabled for new preferences. |
| 1.1.7 | Six supplied action SVGs compiled into pixel assets; .tinypeep branding; compatibility identifiers retained. |
| 1.1.6 | File-information panel, in-app license reader and source access; no additional metadata decoder. Earlier packages bundled source ZIPs. |
| 1.1.5 | Supplied multi-resolution application icon; engine and corresponding sources remained build 1.1.4. |
