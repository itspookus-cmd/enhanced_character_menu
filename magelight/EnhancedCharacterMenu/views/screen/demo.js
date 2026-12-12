// Made-up gear for looking at the page in a browser, without the game. app.js loads this only when Magelight isn't there.
(function () {
	"use strict";
	const item = (formID, name, tier, icon, extra) =>
		Object.assign({ formID, listIndex: 0, name, count: 1, kind: "item", equipped: false, tier, icon }, extra || {});

	// tiers: 0 Common, 1 Uncommon, 2 Rare, 3 Epic, 4 Legendary, 5 Mythic. weapons use the shipped icon pack
	const P = "icons/Skyrim Weapon Icons/";
	const sword = item(1, "Daedric Sword", 4, P + "2 Legendary/Daedric_Sword.png", { equipped: true });
	const shield = item(2, "Glass Dagger", 2, P + "4 Rare/Glass_Dagger.png", { equipped: true });
	const helm = item(3, "Dragonplate Helmet", 4, "", { equipped: true });
	const body = item(4, "Dragonplate Armor", 4, "", { equipped: true });
	const hands = item(5, "Glass Gauntlets", 2, "", { equipped: true });
	const feet = item(6, "Steel Plate Boots", 1, "", { equipped: true });
	const neck = item(7, "Amulet of Talos", 0, "", { equipped: true });
	const ring = item(8, "Gold Diamond Ring", 0, "", { equipped: true });
	const shout = item(9, "Unrelenting Force", 5, "", { equipped: true, kind: "shout" });

	const box = (i, label, left, row, eq, items, extra) =>
		Object.assign(
			{
				box: i, label, left, row, available: true, note: "",
				name: eq ? eq.name : "", formID: eq ? eq.formID : 0, listIndex: 0, tier: eq ? eq.tier : 0, icon: eq ? eq.icon : "",
				items: items,
			},
			extra || {}
		);

	const state = {
		layout: {
			boxSize: 64, boxGap: 20, leftX: -295, rightX: 295, columnY: 20, boxOpacity: 0.55, showLabels: true, showCounts: true,
			showIcons: true, gridColumns: 4, gridRows: 4, cellScale: 0.9, offsets: [],
		},
		boxes: [
			box(0, "Power", true, 0, shout, [shout, item(10, "Fire Breath", 5, "", { kind: "shout" }), item(11, "Battle Cry", 4, "", { kind: "spell" })]),
			box(1, "Right Hand", true, 1, sword, [
				sword, item(12, "Iron Sword", 0, P + "6 Common/Iron_Sword.png"), item(13, "Steel War Axe", 0, P + "6 Common/Steel_War_Axe.png", { count: 2 }),
				item(14, "Chillrend", 5, P + "1 Mythic/Chillrend.png"), item(15, "Dawnbreaker", 5, P + "1 Mythic/Dawnbreaker.png"),
				item(16, "Ebony Mace", 3, P + "3 Epic/Ebony_Mace.png"), item(17, "Elven Bow", 1, P + "5 Uncommon/Elven_Bow.png"),
				item(18, "Firebolt", 2, "", { kind: "spell" }), item(19, "Healing", 0, "", { kind: "spell" }),
			]),
			box(2, "Left Hand", true, 2, shield, [shield, item(20, "Iron Dagger", 0, P + "6 Common/Iron_Dagger.png"), item(21, "Torch", 0, "", { count: 3 })]),
			box(3, "Ring", true, 3, ring, [ring, item(22, "Silver Ring", 0, "")]),
			box(4, "Ring 2", true, 4, null, [], { available: false, note: "One ring" }),
			box(5, "Head", false, 0, helm, [helm, item(23, "Iron Helmet", 0, "")]),
			box(6, "Body", false, 1, body, [body, item(24, "Leather Armor", 0, "")]),
			box(7, "Hands", false, 2, hands, [hands]),
			box(8, "Feet", false, 3, feet, [feet, item(25, "Fur Shoes", 0, "")]),
			box(9, "Neck", false, 4, neck, [neck]),
		],
	};

	const cards = {
		1: { type: "Sword", stats: [["Damage", "14"], ["Weight", "16"], ["Value", "1250"]], effects: ["Absorb 15 points of health."], description: "" },
		15: { type: "Sword", stats: [["Damage", "12"], ["Weight", "10"], ["Value", "740"]], effects: ["Undead targets take 10 points of sun damage and may explode."], description: "Meridia's blade of light." },
	};
	const names = {};
	state.boxes.forEach((b) => b.items.forEach((it) => (names[it.formID] = it)));

	window.magelightDemoSend = (text) => {
		const [verb, formID, list] = text.split(" ");
		if (verb !== "card") return;
		const it = names[formID] || { name: "?", tier: 0 };
		const extra = cards[formID] || { type: "Armor", stats: [["Armor", "29"], ["Weight", "8"], ["Value", "400"]], effects: [], description: "" };
		const tierName = ["Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic"][it.tier || 0];
		setTimeout(
			() => window.ECM_DEMO.onCard(JSON.stringify(Object.assign({ formID: +formID, listIndex: +list, name: it.name, tier: it.tier, tierName }, extra))),
			30
		);
	};

	window.ECM_DEMO.onState(JSON.stringify(state));
})();
