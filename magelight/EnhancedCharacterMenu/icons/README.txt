Enhanced Character Menu - icon pack
===================================

Item pictures go anywhere in this folder. They should be transparent: the screen puts each item's rarity
colour behind its picture, in a Destiny-style frame. For each item the first match is shown:

  1. icons/<plugin>/<form ID>.png      one exact item, e.g. icons/Skyrim.esm/012EB7.png (Iron Sword)
  2. a name in an index.csv             e.g. Northglass/index.csv: name,file,tier - file from the index's folder
  3. a file named after the item        Daedric_Sword.png, "Mehrunes Razor.png" - in any folder under icons/.
                                        Case, spaces, underscores and punctuation don't matter.
  4. 2 and 3 without " of ..."          Steel_Battleaxe also covers "Steel Battleaxe of Fiery Souls"
  5. icons/types/<type>.png             every item of a type, e.g. icons/types/weap_sword.png

- .png, .jpg and .webp all work, square, transparent, about 256 px.
- Rarity comes from the rules in ../rarity.csv and the item's material (see the mod's README). An index's
  tier column is used only for items those rules can't place, such as clothing and jewellery.
- Form IDs: the six hex digits without the plugin's load order (the last six of 0x02012EB7), as xEdit
  shows them; for a light plugin, the last three.

Types for icons/types/: weap_dagger, weap_sword, weap_waraxe, weap_mace, weap_greatsword, weap_battleaxe,
weap_warhammer, weap_bow, weap_crossbow, weap_staff, weap_other, armor_head, armor_hood, armor_circlet,
armor_body_heavy, armor_body_light, armor_cloth, armor_hands, armor_gloves, armor_feet, armor_shoes,
armor_shield, armor_amulet, armor_ring, armor_accessory, misc_tool (torches), misc (spells, powers, shouts).

In game, F7 > Enhanced Character Menu > Item pictures > "Write the icon list" writes icon-list.csv
next to this folder: every weapon, armour, torch, spell, power and shout in your load order, its rarity,
and which picture it gets (and how it was found), so you can see what's still missing. New pictures
show the next time the inventory opens.

Northglass is the owner's pack of 659 base-game items (434 pictures; see Northglass/README.txt). Its
weapons from the earlier Skyrim Weapon Icons pack had their flat tier background taken out, so they sit
on the rarity colour like the rest (tools/northglass.py in the source repo does this).
