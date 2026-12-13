# Acknowledgments

Cue is made by Gabriel Benzoni at .tinypeep. These people helped make it better.

## Translation

- **omni38** (GitHub: https://github.com/omnizs38): review of the Russian translation and
  wording suggestions, contributed in pull request #3. Several of those suggestions
  are part of Cue's Russian interface since 1.2.

## Code

- **omni38** (GitHub: https://github.com/omnizs38): an audit of the installer and playback state,
  contributed in pull request #13. Since 1.2.3 an update is staged and swapped in with rollback
  (an interrupted update leaves the previous version whole), a damaged installer can no longer
  start an uninstall, several audio tracks played at once are remembered, and Windows' media card
  keeps the right play / pause state.

- **omni38** (GitHub: https://github.com/omnizs38): a security proposal for the phone remote,
  in pull request #20. Since 1.4 a phone proves it is paired by answering a challenge instead
  of sending its credential, its requests are signed so they cannot be replayed, the credentials
  are sealed on the PC with DPAPI, and updates are fetched only from GitHub's own hosts. The
  idea and much of the design are theirs; the review is in SECURITY.md.

- **omni38** (GitHub: https://github.com/omnizs38): an audit in pull request #29. Since 1.5 the
  phone remote remembers which folders are series and keeps the pictures it uses most, an update
  that cannot be checked opens its page instead of failing, and the MSVC build links the subtitle
  sync's speech detector.

## Testing and feedback

- **DetroNot74** (GitHub: https://github.com/DetroNot74): careful bug reports with
  screenshots and ideas, in issues #9 to #12. Cue 1.2.2 keeps a maximized window maximized
  when the next file opens, keeps up next clear of the window's buttons, and brings black and
  white music and the keyboard shortcut sheet thanks to them.

- **ryee123123** (GitHub): the idea of NVIDIA RTX Video Super Resolution and smoother motion,
  in issue #14. Both arrive in Cue 1.3.

## Open-source work

Cue stands on libmpv, FFmpeg and the other components, fonts and tools credited
under "Licenses and components" and "Asset authorship and licenses" in this reader.
