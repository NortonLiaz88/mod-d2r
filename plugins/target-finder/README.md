# Target Finder

A plugin for the original Diablo II: Lord of Destruction, version 1.14d, in single player.

It reveals the whole automap of the area where you are, with its exits, waypoint, chests and quest objects.
It also lets you pick a target in that area, or an important area of the act, and follow an arrow to it.
It uses skills, a town portal and a rejuvenation potion with one key.
It organizes your potions: it fills the belt, picks up the ones you need, and does not let you waste them.
It also picks up gold, organizes the backpack, and says which items to wear, put in the cube, keep or sell.
It gives the items on the ground clearer names, hides the ones without value, and tells you when a good one drops.
A Christmas theme brings snow, lights and Santa hats. A menu inside the game turns each of these on or off.

Revealing the map, the arrow, the routes to other areas, the way on foot, the potions, the gold, the backpack, the
item hints, the menu, the lines of status, the loot filter and the icons work in the running game. The Santa hats and the
lights on the trees work there too, also with a Glide wrapper (`-3dfx`). The marked points pass their tests with a fake game,
but have not been checked in a running game yet. The same goes for the icons of waypoints that the parchment map used to hide.

The shortcuts for skills work in the running game. The longer stamina and the larger cube pass their tests with a fake game,
but have not been tested in a running game yet.

## Install

1. Back up your saves (`Saved Games\Diablo II`). The game saves the revealed map with the character.
2. Copy `version.dll` and `target-finder.ini` from `dist/target-finder/` to the folder of `Game.exe`.
   If that folder already has a `version.dll`, stop: it belongs to another mod.
3. Start the game as usual. "Target Finder loaded. F12 opens the menu." appears when you enter a game.

To uninstall, first turn the larger cube off in the menu if you use it (see [Larger cube](#larger-cube)). Then delete both files.

## Use

| Key | Action |
| --- | --- |
| F12 | Open or close the menu |
| Keys of the skills | Use their skill at the mouse, for as long as you hold the key; the skills of the mouse stay the same |
| X | Open a town portal |
| F | Drink a rejuvenation potion of the backpack |
| F11 | Reveal the automap of the current area |
| F9 | Go to the next target of the current area |
| Ctrl + F9 | Go to the next important area of the act, in the order of the story |
| Middle mouse button | Mark the point under the mouse on the open automap |
| Shift + F9 | Hide the arrow |
| F10 | Show or hide the item hints |
| Ctrl + F10 | Turn the Christmas theme on or off |
| Shift + F11 | Organize the backpack |
| Ctrl + F11 | Turn the potion and gold organizer on or off |

The targets come in this order: quest objects, exits, waypoint, bosses with a fixed place, special chests.
In each group, the first one is the closest to where you were when you first pressed the key in that area.

The arrow turns around your character and shows the name and the distance. When the target is close, the arrow points down
at it. The arrow and the distance follow the way on foot, around walls and water, and the open automap shows that way.
If the plugin finds no way, for example to a point in the water, the arrow and the line go straight to the target.

On the way to another area, the arrow points at the exit that leads there and shows how many areas are left. It changes by itself in each new area. In the
last area it points at the quest object or the boss, if the map places one. The way does not use waypoints or portals that
open during the game, so Canyon of the Magi and the temple of Nihlathak are not reachable from their towns.

### Icons on the automap

Each area that you reveal, or search with F9, gets icons for its places. They keep showing until you leave the game:

| Icon | Color | Place |
| --- | --- | --- |
| Scroll | Purple | Quest object |
| Door | Yellow | Exit |
| Portal | Blue | Waypoint |
| Skull | Red | Boss |
| Chest | Green | Special chest |
| Pin | White | The point that you marked |
| Rune, crown, armor | Orange, gold, green | A good rune, unique item or set item on the ground |

Put the mouse over an icon to read its name. An icon stays after you open the chest or finish the quest.
The menu turns the icons of the places off in the tab Map, and the ones of the items in the tab Loot.

### Menu

F12 opens a menu over the game, with the tabs Map, Potions, Items, Loot, Interface, Christmas and Keys. Each change works at once, and the
plugin saves it in `target-finder.ini`. The game goes on behind the menu, so open it in a safe place.

Use the mouse, or the keyboard: Tab changes the tab, the arrows choose a row and change its value, Enter or Space presses it,
and Esc closes the menu. A click on the menu does not move your character. Gray rows have no effect until you turn on the
first row of their tab. In Keys, a key that already has another use here is skipped.

### Shortcuts

The keys that you gave to skills in the game (F1 to F8 at first) work like more buttons of the mouse. Each one uses its own
skill, where the mouse is, until you let the key go. The two buttons of the mouse keep their skills: the right one shows the
skill of the key only while the character uses it. It does not matter if you chose the skill for the left or the right button.
An aura is the exception: it stays on the right button, because it only works there. In towns, the keys use only the skills
that work there, and over a panel or the bar they do nothing.

To give a key to a skill, click one of the two skill buttons of the bar, hold the mouse over a skill and press the key.

X opens a town portal with a tome or a scroll of the backpack. F drinks a rejuvenation potion of the backpack: a full one when
you have less than 65% of your life, and a small one otherwise.

The tab Keys of the menu changes these keys and turns the quick use of skills off. If you give the same key another use in the
options of the game, the shortcut stops and says so.

### Stamina

The stamina lasts three times longer when you run. The last row of the tab Potions changes this: like the game, 2, 3 or 5
times longer, or without a limit.

### Larger cube

The tab Items has a switch for a Horadric Cube of 10 x 7 squares instead of 3 x 4. It is off at first, because it changes what
the game saves:

1. Turn the switch on in the game. The plugin first copies all characters to a new folder, `backup-before-large-cube-` and the
   date, beside the saved characters.
2. Close Diablo and open it again. The cube is now larger for all characters.

Put the ingredients of a recipe in the 3 x 4 squares with a gold line, and press the button of the cube. It uses only the items
that are completely inside of them. The other squares are for the gems, runes and other items that you only keep, and the
recipes leave them alone. If the gold squares have no recipe, the cube tries all of its items together, like the original one.

Items in the new places could be lost if the game loads the character with the small cube. So the plugin remembers who has
items there, and the switch does not go off before those places are empty. Without the plugin nothing protects them: turn the
switch off before you delete `version.dll`. The state of the cube is in `target-finder-cube.ini`; keep that file. Do not use the larger cube in games with other players.

The game keeps each character in a file of at most 8192 bytes, and stops saving, without a message, when the items need more.
With the larger cube on, a red message says so when the file is about 90% full. To go back to a copy, close the game and copy the files of its
folder over the ones beside it.

### Potions

The screen shows how many potions you carry, above your life, for example `Life 8/10  Mana 10/10  Rejuvenation 2/4`.
The organizer never drinks for you. It does four things:

- **Fills the belt** with the potions of the backpack, the weakest first. The first two columns are for life and the last
  two for mana. A potion in the wrong column goes to the right one, or to the backpack.
- **Picks up potions** that are very close to you, until you carry the number in `target-finder.ini`. It takes the strongest
  first, and leaves the ones that you dropped. It does not pick up in towns.
- **Replaces a weak potion.** When you already carry that number and a stronger potion is very close to you, it drops your
  weakest one of the same type and takes the strong one. It waits while a monster is within about 20 steps, and while you
  hold a mouse button. `replace=0` in `target-finder.ini` turns this off.
- **Keeps a potion that you do not need.** With 95% of your life or more, the key of a life potion does nothing. The same
  goes for mana. A rejuvenation potion is kept only when both are full. Potions for the mercenary are never stopped.

It waits while you hold an item, or while the inventory, the stash, a shop, a conversation or the menu is open.
The game picks the column for a potion from the ground, and the organizer corrects it right after. For that, the potion
passes through the cursor for a moment, so it waits until you release the mouse buttons.
Rejuvenation potions have no column, so they stay in the backpack. The line `columns` in `target-finder.ini` changes this.
Scrolls and other items in the belt stay where they are, and no potion goes to their column.

### Gold

Outside of towns, the plugin picks up the gold that is very close to you, until you carry the most that your level allows.
The character does not walk to it by itself. `pick_up=0` in the section `[gold]` of `target-finder.ini` turns it off.

### Backpack

Shift + F11 moves the items of the backpack so that the free squares are together, and large items fit. It works with the
inventory open or closed. Each item passes through the cursor for a moment, and the plugin ignores your clicks during
that moment, so use it when no monster is near. If you hold a mouse button, it waits.
A charm has no effect while it moves. If the backpack is as good as the plugin can make it, nothing moves.

### Item hints

F10 turns the hints on. While the inventory is open, each item of the backpack has a colored frame, and a list on the left
half of the screen says why. The list hides when another panel, such as the stash, is open there. The plugin only shows
hints: it does not move or sell any item.

| Frame | Group | Items |
| --- | --- | --- |
| Green | Wear | You can use it now, and it is better than the item in use. The list shows what you win and lose |
| Blue | Cube | You have the three equal gems, runes or potions that the Horadric Cube upgrades, counting the stash and the cube |
| Purple | Identify first | Its attributes are not known yet |
| Gold | Keep | Unique, set and crafted items, gems, runes, jewels, charms, plain items with sockets, and good magic and rare items |
| Red | Sell | The other weapons, armor and jewelry, with the price that a merchant pays |

The plugin compares items by their defense or damage and by a sum of their attributes, so it does not know your build.
It compares a weapon only with one of the same kind. Potions, scrolls, keys and quest items have no frame.

### Loot

The names of the items on the ground change while you hold Alt, and under the mouse:

- **Colors:** runes are orange, gems dark green, life potions red, mana potions blue and rejuvenation potions purple.
- **Details:** `[ethereal, 4 sockets]` after the name, and the number of a rune. The level of the item is off at first.
- **Good drops** have stars around the name, a message, a sound and an icon on the automap. They are unique items, set
  items, and runes from Ral (8) on. An item that you drop yourself has no message.

`Hide on the ground` leaves names out while you hold Alt. Each step also hides the ones of the steps before:

| Step | Hidden |
| --- | --- |
| Junk (at first) | Inferior weapons and armor, and potions for throwing, stamina, poison and cold |
| + Plain | Normal and superior weapons and armor without sockets, arrows, bolts, keys, tomes and scrolls |
| + Magic | Magic weapons and armor |

Items with sockets, ethereal items, rings, amulets, charms, jewels, runes, gems, other potions, quest items, and set, rare,
unique and crafted items always show. You can also hide small piles of gold. A hidden item is still there: its name appears when the
mouse is over it, and you can pick it up. The filter only changes what the screen shows, and never moves an item.

### Interface

The left end of the screen shows the name and the monster level of the area, and how much experience is left to the next level.
The numbers of life and mana stay over the globes. They are the ones of the game itself: a click on a globe still hides them,
until you enter another area. The tab Interface of the menu turns each of these on or off, and the line of the potions too.

The plugin reads the size of the screen and the place of the backpack from the game, so it also fits larger resolutions, such as
the ones of [SGD2FreeRes](https://github.com/mir-diablo-ii-tools/SlashGaming-Diablo-II-Free-Resolution). This was not tested
in a running game yet.

### Christmas theme

Snow falls in the outdoor areas and lies on the ends of leaves and on roofs. A string of lights hangs at the top of the screen,
and snow lies on the bar at the bottom. The ground stays as it is.

One in five of the large trees has strings of small lights. Most of the lights stay on, and a few at a time take turns to rest.
`lights=20` in the section `[christmas]` of `target-finder.ini` says how many of 100 trees have them, and 0 turns them off.

Half of the monsters and townspeople that look human wear a Santa hat, and some of them carry a weapon in the colors of a
candy cane. `hats=50` in the section `[christmas]` of `target-finder.ini` says how many of 100 wear one. Animals, demons and
the dead have no hats.

Ctrl + F10 turns the whole theme on or off at any moment, and the plugin saves your choice as `enabled=1` or `enabled=0` in
the same section. The menu also turns the falling snow, the edges of the screen and the snow on trees on or off one by one.

### Settings

The menu changes all of them. They are in `target-finder.ini`, which you can also edit while the game is closed.

If something goes wrong, `target-finder.log`, in the same folder, says what happened.

## How it works

`Game.exe` loads `version.dll` from its own folder before the one in Windows. The plugin passes the original functions on to
Windows, and changes no file of the game. In memory, it replaces the pointer to `PeekMessageA`, to run once in
each turn of the main loop, three calls in the function that draws a frame, to draw the arrow under the game's panels, and the
item hints and the menu over them, and two calls made just before the game uses an item, to keep the potions that you do not need.

For the loot, three calls change: the two that write the name of an item on the ground, and the one that finds a place for a
label. For a hidden item, the last one answers that there is no place, and the game leaves that label out by itself.

For the shortcuts, the 17 jumps to the function that selects a skill go through the plugin. The plugin
remembers the skill of the right button, lets the game put the skill of the key there, and presses the right button for the
game. When the key goes up and the character is done, the plugin gives the button its own skill back, with the same command
that the game sends when you choose a skill.

For the stamina, the call that takes stamina at each step of a run goes through the plugin, which passes on only a part. For
the cube, the plugin changes the size in the table of `inventory.txt` right after the game loads it, in memory only, and draws
its own picture of the squares over the panel. If another mod already changed one of these places, that part stays off. When you
press the button of the cube, the items outside of the gold squares get another page number for the game while it looks for
a recipe and takes the ingredients, so it does not see them. PlugY also changes
how the game loads that table, and stops the game if another mod was there first, so the plugin uses other places.

D2GL draws dark boxes and texts after all lines. So the box behind the menu has holes where lines paint an icon or a frame.

The main loop looks at each message of Windows before it takes it. While the menu is open, the plugin removes the clicks and
keys that are for the menu at that point, so the game never sees them.

On the automap, the game keeps one floor icon for each place. The [parchment map](../../tools/automap) gives an icon to plain
ground too, and that hid the waypoints, bridges and other floor icons on top of it. One changed call lets them take the place
of the ground.

The snow on the trees needs no files either. When the game loads the pixels of a tile, one more changed call covers the parts
that stand out with the nearest light colors of the palette of that act.

For the lights, the plugin makes tiles that have only the bulbs, on the branches of that tree. Four changed calls draw one of
them right after the tree, in the same place and with full light. So what stands in front of the tree hides its lights too.

The game draws a monster in parts, such as the head, the body and the weapon. Three more changed calls give it another picture
for the head: the plugin finds the head in the picture of the game, paints a hat on a copy, and packs it like a frame of a DC6
file. It does this once for each frame, in memory. The game then draws it with its own light and walls.

To move or pick up an item, it sends the same command as your click, so the game applies its own rules.

It turns itself off if `Game.exe` is not version 1.14d, and it does nothing in a network game.

The addresses in `src/game.h` were checked in the disassembly of `Game.exe` 1.14.3.71.
Most were first found in [d2bs](https://github.com/noah-/d2bs/blob/master/D2Ptrs.h).

The idea of the loot filter comes from [d2lootfilter](https://github.com/dschu012/d2lootfilter). The code here is new.
The icons come from [game-icons.net](https://game-icons.net) (CC BY 3.0), made by Lorc, Delapouite and Caro Asercion. [Which one made each](icons/README.md).

## Build

`./build.sh` runs the tests and builds the DLL into `dist/target-finder/`. It runs on Linux or WSL.
