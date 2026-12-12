Enhanced Character Menu - icon pack
===================================

Put item pictures in this folder. For each item the first file found is shown:

  icons/<plugin>/<form ID>.png        one item
                                      e.g. icons/Skyrim.esm/012EB7.png  (Iron Sword)
                                           icons/Dawnguard.esm/00F39F.png
  icons/types/<type>.png              every item of that type without a picture of its own
                                      e.g. icons/types/weap_sword.png, icons/types/armor_head.png

- .png, .jpg and .webp all work. A transparent PNG looks best: the box behind it is coloured by the
  item's tier. Square pictures, 256x256 or so.
- The form ID is the six hex digits without the plugin's load order (the last six of 0x02012EB7), as
  xEdit shows them. For a light plugin (ESL, or ESP flagged light) it's the last three digits.
- Upper or lower case doesn't matter.

Types: weap_dagger, weap_sword, weap_waraxe, weap_mace, weap_greatsword, weap_battleaxe, weap_warhammer,
weap_bow, weap_crossbow, weap_staff, weap_other, armor_head, armor_hood, armor_circlet, armor_body_heavy,
armor_body_light, armor_cloth, armor_hands, armor_gloves, armor_feet, armor_shoes, armor_shield,
armor_amulet, armor_ring, armor_accessory, misc_tool (torches), misc (spells, powers, shouts).

In game, F7 > Enhanced Character Menu > Item pictures > "Write the icon list" writes icon-list.csv
next to this folder: every weapon, armour, torch, spell, power and shout in your load order, with the
file name its picture needs and whether you have it yet. New pictures show the next time the
inventory opens.
