COP STOPPER: TRYONE EDITION  -  top-down Nintendo DS game (.nds)
================================================================

This folder is the SOURCE of the game. The file you put on the microSD card is
copstopper.nds, which you build from this source (steps below). One .nds file
works on both:
  * Nintendo DS / DS Lite  - flashcart (R4, Acekard, etc.) microSD card
  * Nintendo 3DS / 2DS     - through TWiLight Menu++ (DS mode), microSD card

CONTROLS
  D-pad ......... move (on foot) / steer + gas + brake (in a car)
  A ............. fire / attack          B ... run (on foot) / handbrake (car)
  X ............. get in / out of a car  Y ... rob the store you stand at
  L ............. next weapon            R ... reload
  SELECT ........ swap Tryone / Mo
  START ......... menu: story mode on/off, gun store shop (when at a gun store)
You start with only the knife. Buy guns at the red gun stores (START menu).

BUILD THE .nds WITHOUT INSTALLING ANYTHING (GitHub, free)
  1. Make a free GitHub account and create a new repository.
  2. Upload these files, keeping the folder: main.c, Makefile, README.txt,
     and .github/workflows/build.yml  (drag and drop on the repo page; the
     "." in .github matters).
  3. Open the repo's "Actions" tab. The "Build NDS" job runs by itself
     (or press "Run workflow"). Wait for the green check.
  4. Click the finished run, download the artifact "copstopper-nds"
     (a zip), and unzip it to get copstopper.nds.

BUILD ON YOUR OWN COMPUTER (optional)
  Install devkitPro with the nds-dev group, then run:  make

PUT IT ON THE microSD CARD
  Nintendo DS with a flashcart:  copy copstopper.nds anywhere on the card.
  Nintendo 3DS / 2DS:  needs custom firmware (Luma3DS) and TWiLight Menu++.
    Copy copstopper.nds to  sd:/roms/nds/  and launch it from TWiLight Menu++.
  Always back up your card first.

NOTES
  * This is a simplified top-down version of the browser game, made for the
    DS hardware (256x192 top screen, text HUD on the bottom screen).
  * I tested the game logic on a PC with a stand-in for the DS libraries, but
    the real DS build and real hardware were NOT tested. If the build fails,
    copy the error text from the Actions log and ask for a fix.
