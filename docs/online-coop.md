# Online co-op by streaming

BLiNX 2's two-player mode is local: both players share one machine and
one screen. There is no built-in online play yet. You can still play it
with a friend over the internet by streaming: the host runs the game, the
friend sees the video, and the friend's controller reaches the host's PC
as a second controller.

**Contents:** [How it works](#how-it-works) |
[Before you start](#before-you-start-the-player-2-check) |
[Steam Remote Play](#steam-remote-play-together) | [Parsec](#parsec) |
[Limits](#limits) | [Troubleshooting](#troubleshooting)

## How it works

| | Steam Remote Play Together | Parsec |
|---|---|---|
| Host | Steam on a machine Steam can stream from: Windows, macOS, Linux or the Steam Deck | Windows for controller play: Parsec's [feature matrix](https://support.parsec.app/hc/en-us/articles/32381463419924) lists no gamepad support on a macOS host, and its help center lists Linux as client only |
| Friend | Steam (or the Steam Link app, one guest) | The Parsec app and a Parsec account |
| Game support | Not official for non-Steam games: it may work, it may not | Any game that reads an Xbox controller, which BLiNX 2 does |
| The friend's controller | Arrives as a controller on the host | Arrives as a virtual Xbox 360 controller on the host |

Only the host needs the game. The friend never installs anything from
this project.

## Before you start: the player 2 check

The game gives player 1 to the first controller it sees and player 2 to
the next, and it moves a controller that has never been pressed out of
the way of the first one that is. The keyboard and mouse always add to
player 1 and never count as a controller. So:

1. **The host uses a controller,** not the keyboard. With only the
   keyboard on the host, the friend's controller becomes player 1 and both
   of you drive the same character.
2. **Connect the host's controller and press a button on it** before the
   friend joins.
3. Then let the friend join and press a button. Their controller is
   player 2.
4. Choose the two-player mode in the game's menus and check that each of
   you moves your own character.

If the friend ends up as player 1, see [Troubleshooting](#troubleshooting).

If the friend's stream drops and comes back, their controller gets
player 2 back, as long as the host's controller stayed connected.

## Steam Remote Play Together

Steam's [Remote Play FAQ](https://help.steampowered.com/en/faqs/view/0689-74B8-92AC-10F2)
says streaming non-Steam games "may work but is not officially
supported". BLiNX 2 is not sold on Steam, so this route is best effort:
try it, and use [Parsec](#parsec) if it does not work for you.

1. Add the game to Steam: **Games > Add a Non-Steam Game to My Library**,
   then pick the game's executable (on the Steam Deck or Linux, the bundle's
   `install.sh --steam` adds it for you).
2. **Start the game from Steam,** never from its folder. Started outside
   Steam, Steam's desktop layout turns controllers into a mouse and keys
   (on a Steam Deck the game shows a notice saying so).
3. In the game, open the Steam overlay (`Shift+Tab`), right-click your
   friend in the friends list and choose **Remote Play Together**.
4. When the friend accepts, they see the game. Do the
   [player 2 check](#before-you-start-the-player-2-check).
5. In the overlay you can choose whether the friend may use your keyboard
   and mouse. Leave that off: the keyboard is always player 1.

What can go wrong on this route:

- The Remote Play Together option is missing, or the friend's screen
  stays on loading: Steam did not attach to the game. Restart it from
  Steam; if it still fails, use Parsec.
- On a Linux host, Steam needs `/dev/uinput` access to create the friend's
  controller, and the host gets no rumble on it (Steam's FAQ).
- Steam's invite link for a friend without Steam (one guest) goes through
  the Steam Link app; it is not known whether it works for a non-Steam game.

## Parsec

The host needs Windows. The friend can be on Windows, macOS, Linux or
another device with the Parsec app. Both need a free Parsec account.

**Host:**

1. Install [Parsec](https://parsec.app). In Parsec's host settings,
   install the Virtual USB Driver (Setup Gamepad page) if it is missing:
   guest controllers need it.
2. Start BLiNX 2, then invite the friend: add them as a Parsec friend, or
   click **Share** and send them the link.
3. Accept their request when it shows up. Guests get controller access
   only by default; keep it that way (the keyboard is always player 1).
4. Do the [player 2 check](#before-you-start-the-player-2-check). Parsec
   plugs the friend's controller in when they first press a button, and
   the game picks it up within a second, without a restart.

**Friend:** open the host's link or their name in Parsec, connect a
controller and press a button.

**Settings for low latency:**

- Use wired Ethernet or 5 GHz Wi-Fi at both ends
  ([Parsec's network advice](https://support.parsec.app/hc/en-us/articles/32381352822804)).
- The host's bandwidth limit starts at 10 Mbps; Parsec explains how to
  tune it in [its bandwidth article](https://support.parsec.app/hc/en-us/articles/32381776828820).
- On the friend's side, use the hardware decoder and turn VSync off,
  which adds latency.
- `Ctrl+Shift+M` shows the stream's ping and encode and decode times.

If Steam is running on the host, turn off its option that turns
controllers into a mouse in non-Steam games, or Steam may take the
friend's controller.

## Limits

- **Latency.** The friend presses, the press travels to the host, the
  frame is encoded, sent back and decoded. The friend feels that delay
  on every jump; the host does not.
- **Bandwidth.** The stream needs a steady upload from the host. A slow
  or busy upload shows as blur or stutter.
- **The host does all the work.** The host's PC renders the game and
  encodes the stream at once, and the friend's picture quality depends on
  that encoder.
- **One screen.** The friend sees exactly what the host sees, the shared
  two-player screen included.

## Troubleshooting

| Symptom | Fix |
|---|---|
| The friend is player 1, or both of you move the same character | The host was on the keyboard, or the friend's controller was pressed first. Disconnect both controllers (Parsec: tray icon > Reset gamepad for the friend's), reconnect the host's and press a button on it, then let the friend press theirs. Or restart the game with only the host's controller connected. |
| The friend's controller does nothing | Steam turned it into a mouse: start the game from Steam (Steam route) or turn off Steam's controller-to-mouse option (Parsec). Under Parsec, check that the guest has controller access. |
| One friend's presses count twice | Usually a second controller layer on the friend's machine (Steam Input on the friend's side, DS4Windows, ViGEm tools) sends a duplicate controller. Close it or turn it off. |
| The friend's controller works on the host's desktop but not in the game | On a macOS or native Linux host the game reads controllers only while its window has the focus: click the game window on the host. |
