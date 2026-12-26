![Sanctuary-logo](/github-repo-assets/img/sanctuary-title1.png)

Custom mod for Diablo/Hellfire, based on heavily modified source of The Hell 4.

## Installation

1. Grab latest version of submod from [releases](https://github.com/Nikodemsky/sanctuary/releases/latest)
2. Use your own copy of v0.774 or [download backup](https://drive.google.com/file/d/1p50lTU8JDtfFM8lgLKiXp9vUwr3V4ROT/view)
3. Unpack submod and put the .exe file in the root folder of the main mod (replace existing .exe file)

> [!IMPORTANT]
> Remember about DIABDAT.mpq from your own, genuine copy of Diablo.

## Features

### QOL's:

01. **Custom markings for Stairs/Entrances**

![Map markers](/github-repo-assets/img/map-markers-1.jpg)

> [!NOTE]
> Enabled by default, disable by setting: `set StairLabels off`

02. **Full support for mouse scroll in the main menu**
03. **Added timer for The Den** (Rampaging demon quest)

![Den timer 1](/github-repo-assets/img/den-timer-1.jpg) <br>
![Den timer 2](/github-repo-assets/img/den-timer-2.jpg)

04. **Added pedestal next to statues for Island of the Sunless sea**
* opens portal right away, 
* costs 99% current hp/mp and 5% of current level's xp

05. **Monster tracking on minimap**<br>
tracks aggroed monsters on the minimap, based on implementation of StArchon/Godroll

> [!NOTE]
> Disabled by default, enable by adding:
`set ShowBattleMarkers on`

06. **Custom Statistics / Caps panel**
* Available from character panel, with tabs or by hotkey "/"

![Cap stats panel tab](/github-repo-assets/img/capstats-tab-1.jpg)

07. **Custom meta menu for character selection**

* More informative, than vanilla equivalent
* Adds custom values: playtime overall, sessions and deaths
* Adds quick list of chosen traits/GS's

![Character select meta menu](/github-repo-assets/img/character-select-meta-menu.png)

08. **Streamlined choosing of "hidden" subclasses/GC's**

![Streamlined hidden classes 01](/github-repo-assets/img/hidden-classes-01.png)<br>
![Streamlined hidden classes 02](/github-repo-assets/img/hidden-classes-02.png)

All of the "hidden" sublasses can be found under "Outlanders" category in Class selection tab.<br>
They keep all the native mechanics - it's just have been made easier to find/play them from get-go.

09. **Custom config menu ingame**

* Automatically adds new options from new versions of mod and removes the redundant ones
* Allows changing options on-the-fly (including resolution / display type)
* Fallback to the text version of config.ini, if needed

![Custom config settings ingame](/github-repo-assets/img/custom-config-menu.png)

10. Quick character info on ~ hotkey

* Shows much more info
* Allows to quickly share build info with others
* The quick info is also added to the `player_data_output.txt` file in root folder, in case you want to copy specific character info outside the game

![Quick character info](/github-repo-assets/img/quick-info-char.png)

11. Custom bottom HUD/UI ingame

* Comes with two versions: with no black box and compact
* Both versions uses tooltips as replacements for infos about chests/shrines/barells etc.

![Custom HUD 01](/github-repo-assets/img/custom-bottom-hud-01.png)<br>
![Custom HUD 02](/github-repo-assets/img/custom-bottom-hud-02.png)

12. Three, new custom made quest markers

* Comes in two versions - static and animated

### Mechanics:

01. **New GC for Hydramancer - Inquisitor's favour**, converts Acid element to holy one for hydras;
02. **Redesigned synergies for hydramancer**;
03. ~~**New GC for Guardian - Siegemaster**, allows to summon Trapper and Bombardier minions~~ [**WIP**] // Temporarily disabled;
04. **Terminator/ES/SM are alowed in multiplayer**, probably gonna feel OP as hell, but who am I to stop you?
05. **Nightkin GC/subclass is allowed in multiplayer**, of course it required additional failsafe changes, to prevent desync, but he's mostly untouched;
06. **Warlord is allowed in multiplayer**, probably might feel OP in case of multiple Warlord players, but again - that's your choice;

### Custom functionalities

01. **Shared stash**

> [!NOTE]
> disabled by default, enable by toggle:
`set SharedStash on` in the config

* available only for default single player mode
* each new stash tab costs 3x more, than personal equivalent
* items, that could morph or would be incompatible with current character will simply be locked
* Access via "Open safe deposit box" option, Gillian

02. **Rich presence for Discord**

![Rich presence - Discord 1](/github-repo-assets/img/rich-presence-1b.jpg) <br>
![Rich presence - Discord 2](/github-repo-assets/img/rich-presence-2b.jpg)

> [!NOTE]
> enabled by default, disable by setting:
`set DiscordRichPresence off` in the config file

03. **Linux compability layer for wine/proton**
* Works with `set DDraw off`
* Enabled by default, no need for additional configurations
* <ins>Incorporated into The Hell 4, as of v0.811</ins>
* Tested on KDE/Xfce/Gnome/Cinnamon desktop enviroments

04. **Ravenholm revisited**
* Custom textures for buildings
* Fixed collision
* Added minimap rendering support
* <ins>Incorporated into The Hell 4, as of v0.820</ins>

![Ravenholm 1](/github-repo-assets/img/ravenholm-1.jpg)

05. **Custom sprites for pistoleer**

![Pistoleer sprite 1](/github-repo-assets/img/pistoleer-sprite-1.gif) ![Pistoleer sprite 2](/github-repo-assets/img/pistoleer-sprite-2.gif) ![Pistoleer sprite 3](/github-repo-assets/img/pistoleer-sprite-3.gif)

* Based on completely new 3D model
* Uses profesionally made (paid) animations
* <ins>Absorbed into The Hell 4, as of v0.853</ins>

06. **Custom sprites for Guardian**

![Guardian sprite 1](/github-repo-assets/img/guardian-sprite-1.gif) ![Guardian sprite 2](/github-repo-assets/img/guardian-sprite-2.gif) ![Guardian sprite 3](/github-repo-assets/img/guardian-sprite-3.gif)

* Based on completely new 3D model
* Uses profesionally made (paid) animations
* <ins>Absorbed into The Hell 4, as of v0.870</ins>

07. **Optimizations**

A LOT of optimizations has been done - not only to bump FPS count, but also to reduce the download size.

### Content:

01. **New weapon variation for Pistoleer - double gun**

* Available through "Ambidextrous" perk
* Uses custom sprites

_________________

### TO DO's

- [ ] Show current debuffs as icons or text infos in UI
- [ ] Further works on Siegemaster (as of now, it's just baseline)
- [ ] Rebalance paladin (mostly hammers)
- [ ] Make Midas set actually fully obtainable
- [ ] Lift ban on moving spells after fully clearing quest area (idea from StArchon/Godroll)
- [ ] Further improvements to Monster tracking on the minimap
- [ ] Update languages packs with missing strings

## Under Consideration

- [ ] Custom mechanics for Super Mutant GC
- [ ] Achievements
- [ ] Custom greetings for npc's (VA)
- [ ] Some custom works on Warlord
- [ ] Custom spells
- [ ] Some works on summoners, possibly synergies
- [ ] Custom ailments, starting with ignite based on fire damage
- [ ] Custom works on thief
- [ ] Custom, additional formula for XP; possibly based on dlvl
- [ ] High-level drops
- [ ] Custom works on Gladiatrix, possibly give better chance to drop sigils, in certain circumstances
- [ ] Custom works on Psion
- [ ] Custom sprites for characters, along with Blender export template for easy batching of spritesheets
- [ ] Custom UI icons for vulnerabilities
- [ ] New biomes
- [ ] New monsters (with custom/unique sprites)
- [ ] Companion/Pet for picking up gold and possibly items
- [ ] Custom website for submod
- [ ] Either additonal coloring for loot or some kind of loot filter system
- [ ] Temporary buff system from Ogden - maybe cooking from ingredients (original idea from Mordor/TH)
- [ ] Inventory sorting
- [ ] Allow teleport in Town
- [ ] More statpoints for shrooms on each difficulty
- [ ] Quick identify-all and repair-all through hotkeys (for example shift+lclick)
- [ ] Battle log ([via suggestion on TH4 Discord](https://discord.com/channels/1261720897975357460/1290074250853748779/1575430028798468129))
- [ ] Shared stash/loot for Multiplayer
- [ ] Cow level

<br>
and more.

## Long-term goals

- [ ] More custom sprites for characters
- [ ] Auto-updater (probably Windows only, maybe with some kind of compability layer for Linux)
- [ ] Change the engine to actually draw interface and fonts, instead of upscaling static images for every single thing

## Finished

- [x] ~~Show current statcap~~ done: [e9b2d92](https://github.com/Nikodemsky/sanctuary/commit/e9b2d92270f30c1819b36c111efd33823c990ab2) / [v0.06](https://github.com/Nikodemsky/sanctuary/releases/tag/v0.06)
- [x] ~~Further balance for new hydramancer's synergies~~ Mostly done
- [x] ~~Time counter, for ingame time spent on specific character (probably same implementation, as in for Godroll)~~ done: [e9b2d92](https://github.com/Nikodemsky/sanctuary/commit/e9b2d92270f30c1819b36c111efd33823c990ab2) / [v0.06](https://github.com/Nikodemsky/sanctuary/releases/tag/v0.06)
- [x] ~~New, custom tab with additional info, or stricly technical info for the current character~~ done: [e9b2d92](https://github.com/Nikodemsky/sanctuary/commit/e9b2d92270f30c1819b36c111efd33823c990ab2) / [v0.06](https://github.com/Nikodemsky/sanctuary/releases/tag/v0.06)
- [x] ~~Revamp house textures for Ravenholm~~ done: https://github.com/Nikodemsky/sanctuary/pull/2 / [v0.07](https://github.com/Nikodemsky/sanctuary/releases/tag/v0.07)
- [x] ~~Fix collision for Ravenholm buildings~~ done: https://github.com/Nikodemsky/sanctuary/pull/4 / [v0.07](https://github.com/Nikodemsky/sanctuary/releases/tag/v0.07)
- [x] ~~Add minimap rendering fix/support for Ravenholm~~ done: https://github.com/Nikodemsky/sanctuary/pull/3 / [v0.07](https://github.com/Nikodemsky/sanctuary/releases/tag/v0.07)
- [x] ~~Custom sprites for pistoleer (including custom casting animations)~~ done: https://github.com/Nikodemsky/sanctuary/pull/5
- [x] ~~Custom sprites for Guardian (including custom casting animations)~~ done: https://github.com/Nikodemsky/sanctuary/pull/6
- [x] ~~Sessions and deaths number for characters~~ done: https://github.com/Nikodemsky/sanctuary/pull/9, https://github.com/Nikodemsky/sanctuary/pull/10; the original suggestion for sessions number came from someone in TH4 Discord, but couldn't find the author/reflink, please contact me to add proper ref if you happen to know where it is
- [x] ~~New character selection meta info~~ done: https://github.com/Nikodemsky/sanctuary/pull/11
- [x] ~~Come up with proper title for the submod~~ done: It's "Sanctuary"
- [x] ~~Custom rule for normal mode, allowing to save everywhere (probably same implementation as in Antigrind submod, via GC)~~ done: https://github.com/Nikodemsky/sanctuary/pull/23
- [x] ~~Allow uberbosses in SP (probably also through GC)~~ done: https://github.com/Nikodemsky/sanctuary/pull/23
- [x] ~~Allow jogging/run for SM/Terminator~~ done: https://github.com/Nikodemsky/sanctuary/pull/23
- [x] ~~Double-pistol/Shield for Pistoleer~~ mostly done: https://github.com/Nikodemsky/sanctuary/pull/15, still considering the shield
- [x] ~~Allow destroying barrels with arrows in normal diff ([via suggestion on TH4 Discord](https://discord.com/channels/1261720897975357460/1290074250853748779/1575349238483648533))~~ done: https://github.com/Nikodemsky/sanctuary/pull/23
- [x] ~~Redesign of the ingame UI (the always visible one)~~ done: https://github.com/Nikodemsky/sanctuary/pull/26 / https://github.com/Nikodemsky/sanctuary/pull/27

_________________

### Known issues

* Possible issues on Cosmic desktop Enviroment (linux); might be fixed later, for now use "Emulate desktop" option for your compability layer of choosing (be it Proton or Wine)
* Some of the bugs, that was left in TH4 v.744+ might be still in here; those will be either fixed later with the new source or plucked by hand
* There might be some issues with languages other than english - there's a lot of new texts, that might not be covered in non-standard language of your choosing - if you find any, please report those as issues tagged appropriately
_________________

### Roadmap

Currently on the scope:

1. Ground work for v.10 of the mod

> [!NOTE]
> Siegemaster is currently on hold and is temporarily hidden.<br>
> As for now there was just some ground-work and aside from that, it was just classic Guardian class, gonna get back to him sometime later - ideally, as whole new class.

\+ sometime in the future, update mod base along with newly provided source (for now latest is v.744).

_________________

### Special thanks to

\- [Medalmonkey](https://d2mods.info/forum/memberlist.php?mode=viewprofile&u=52356&sid=a36b4d8cc4a68f2317a38c07511f3242) from [The Phrozen Keep](https://d2mods.info/forum/viewtopic.php?t=69547) forums, for the Spin Spell Pack animations, some of them were used for new sprites<br>
\- [Samuel Couture](https://www.behance.net/scoutart) for great art of Gunsliger, which was used as reference for new Pistoleer<br>
\- [Mam BA](https://www.artstation.com/mamamba) for outstanding art of old warrior, which was used as reference for new Guardian<br>
\- [brush dog](https://www.artstation.com/brushdog) for terrific art of heavy armour, which was used as reference for heavy armour variant for Guardian<br>
\- [Aerlynn](https://github.com/muitdebos) for providing comphehensive documention for Blender, that helped A LOT in the process of extracting frames for sprites

<br>

\- [Mordor](https://discord.com/users/318418200805113857) for making The Hell mod and keeping it alive for so long<br>
\- [rexorcorum](https://discord.com/users/378541242377830400) for providing a lot of useful advices in the process of making new sprites<br>
\- All of the other people, who contributed to The Hell mod over the years - I probably don't even know most of you, but just so you know, I really appreciate all of your work<br>
\- Original/old Blizzard team, you made my childhood awesome