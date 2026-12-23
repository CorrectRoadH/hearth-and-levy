Hearth & Levy @VERSION@
A medieval real-time strategy game where every soldier has a home.


Windows

  Extract the entire ZIP. Keep the art folder and both DLLs beside
  HearthAndLevy.exe, then open HearthAndLevy.exe.

  You need 64-bit Windows 10 or 11, a processor with AVX2 and a
  graphics driver for Vulkan 1.4. Nothing else has to be installed.
  The program is not signed, so Windows may ask about an unknown
  publisher. The release page lists the checksum of the download.

Linux

  Extract the archive and run ./HearthAndLevy. To find the game among
  your applications, run ./add-to-menu.sh once. With --remove it takes
  the entry away again.

  You need an x86-64 processor with AVX2, glibc 2.38 or newer (such as
  Ubuntu 24.04, Debian 13 or Fedora 39), a graphics driver for Vulkan
  1.4, and X11 or XWayland with libX11, libXi and libXrandr.

Both systems

  First person and Hero mode need a graphics card with hardware ray
  tracing. The town view works without it. If the game finds no
  suitable graphics card, update the graphics driver first.

  The first start measures the main menu and picks a quality that suits
  your graphics card. You can change it under Settings, Graphics.
  The game is silent.


First steps

  Choose Quick game for eight adults in four households. Your people
  already build the town centre. Open Build with 5 and place homes and
  a farm beside the first lanes. Check the households with U. How to
  play in the main menu explains the first day and everything after it.

  Local game lets you choose the map, one to three rivals and whether
  they play easy, normal or hard.

Three other ways to start

  Estuary     A river with three bridges and four towns. Scout the
              bank and open Build, Fishing. A wharf costs 72 wood and
              12 stone, a skiff another 24 wood.

  Frontier    A larger town with three rivals. Your leader chooses
              goals, persuades residents and can offer bonuses. The
              15% wage tax is a ceiling.

  Muster      Armies in the field after twelve days of preparation.
              Press Space to begin. Alt+1 selects the army, Alt+2 the
              infantry and Alt+3 the archers.

  Windows     Estuary.cmd    Frontier.cmd    Muster.cmd
  Linux       ./estuary.sh   ./frontier.sh   ./muster.sh


Play together

  Up to four towns share a map over your network. Everyone needs
  version @VERSION@. Windows and Linux can play together.

  One player chooses Host on LAN and passes on the address shown. The
  others enter it, choose Join town and ready up. The host sets teams
  and starts the match. The game uses TCP port 27770. If Windows asks,
  allow private networks. Names are not checked and the connection is
  not encrypted, so play with people you trust.


Saved towns

  Press Escape and choose Save town. The game also saves by itself
  every five minutes and when you leave, and keeps the last three.
  Continue in the main menu opens the newest town. Saved towns lists
  all of them. A match on the network can be hosted again on another
  day. Players return to their towns under the same names.

  Saves belong to one version. Towns of the Alpha need the Alpha.

  Windows     %LOCALAPPDATA%\HearthAndLevy
  Linux       ~/.local/share/hearth-and-levy

  The folder also holds your settings and the log of the last start,
  log.txt. Please add the log if you report a problem.


Controls

  Every key can be changed under Settings, Keys. These are the usual
  ones.

  1  Town and leader     2  People           3  Work and pay
  4  Trade               5  Build            6  Accounts
  I  Inventory           U  Households       T  Trade office
  L  Life skills         J  Town errand      G  Watch
  B  Field orders        9  Controls         Shift+G  War council

  W A S D or middle drag   Move the view
  Mouse wheel              Zoom
  Q, E                     Turn the view
  Home                     Back to the town
  Space                    Pause
  - and +, 0               Pace, normal pace
  Tab                      Hide or show the interface
  Enter                    Write to the other players
  F11 or Alt+Enter         Fullscreen
  Escape                   Back, or the match menu

  Click a resident and press B for orders. Ctrl+A selects everyone, M
  raises a militia and R sends people home. Right-click moves or
  attacks. Ctrl+right click advances and fights on the way.

  Press V to step into the selected resident and again to return.
  W A S D walks, E works for the town and F gathers for yourself. R at
  a building opens its counter. Click to strike, right-click to guard.


Sources and licences

  Hearth & Levy is free software under the MIT licence in LICENSE.txt.
  https://github.com/SamG-Coder/hearth-and-levy

  licences/treegen.txt has the notice of TreeGen's contributors.
  art/fonts holds the typefaces Source Sans Pro and Noto Serif with
  their licence, the SIL Open Font License.
  SHA256SUMS.txt lists the checksums of all files.

  Engine and landscape helpers derive from iso-native
  https://github.com/SamG-Coder/iso-native/tree/5df43f7b8c40604b5d391e4002b2db947dba76bf

  Vegetation comes from treegen-native
  https://github.com/SamG-Coder/treegen-native/tree/f7b595af7b1575b7dd7fb67f33c2697b9152f6f3

  Garment and figure fitting tools derive from iso-rpg-engine
  https://github.com/SamG-Coder/iso-rpg-engine/tree/743186211d790fc2001bc1cb4b59348cf4197988/tools/blender
