// Enhanced Character Menu: the character screen page.
//
// The plugin sends 'ecm_state' (the layout, and each box with what's equipped and what else fits) whenever it changes, and
// 'ecm_card' (an item's details) when asked. The page sends "<command> <args>" on 'ecm_send': frame, equip, unequip,
// card, zoom, close, ready. See src/Page.h in the plugin.
(function () {
	"use strict";

	const ML = window.magelight || null;
	const send = (text) => {
		if (ML) {
			ML.send("ecm_send", text);
		} else if (window.magelightDemoSend) {
			window.magelightDemoSend(text); // demo.js, in a browser
		}
	};

	const STAGE_HEIGHT = 720;
	const CLOSE_DELAY = 350; // ms the grid stays after the cursor leaves it and its box
	const POWER_BOX = 0; // powers and shouts can't be taken off, only swapped

	const $ = (sel, root) => (root || document).querySelector(sel);
	const el = (tag, cls, text) => {
		const e = document.createElement(tag);
		if (cls) e.className = cls;
		if (text !== undefined) e.textContent = text;
		return e;
	};

	const screen = $("#screen");
	const boxesRoot = $("#boxes");
	const grid = $("#grid");
	const gridCells = $(".grid-cells", grid);
	const card = $("#card");

	let state = null;
	const tiles = []; // one per box: { tile, label, others }
	let openBox = -1; // the box whose grid shows
	let gridScroll = 0; // rows scrolled
	let overBox = false;
	let overGrid = false;
	let closeTimer = 0;
	let cardFor = null; // { formID, listIndex, box, anchorBox }
	const cards = new Map(); // "formID:listIndex" -> card JSON from the plugin

	// ---- sizes: the layout is in a 1280x720 stage's units round the screen's centre

	function scale() {
		return window.innerHeight / STAGE_HEIGHT;
	}

	function boxRect(index) {
		const L = state.layout;
		const b = state.boxes[index];
		const s = scale();
		const size = L.boxSize * s;
		const gap = L.boxGap * s;
		const column = 5 * size + 4 * gap;
		const off = (L.offsets && L.offsets[index]) || [0, 0];
		const cx = window.innerWidth / 2 + ((b.left ? L.leftX : L.rightX) + off[0]) * s;
		const top = window.innerHeight / 2 - column / 2 + (L.columnY + off[1]) * s + b.row * (size + gap);
		return { left: cx - size / 2, top: top, width: size, height: size };
	}

	function place(e, r) {
		e.style.left = r.left + "px";
		e.style.top = r.top + "px";
		e.style.width = r.width + "px";
		e.style.height = r.height + "px";
	}

	function iconUrl(path) {
		// paths come from the mod's folder; this page is two folders down
		return "../../" + path.split("/").map(encodeURIComponent).join("/");
	}

	// ---- a tile's look: the item on its tier's colour, its name until there's a picture, or the empty slot

	function fillTile(tile, item, opts) {
		tile.textContent = "";
		tile.className = "tile";
		if (opts.unavailable) tile.classList.add("unavailable");
		if (!item) {
			if (opts.slot) tile.appendChild(el("div", "slot", opts.slot));
			return;
		}
		tile.classList.add("filled", "t" + (item.tier || 0));
		if (state.layout.showIcons && item.icon) {
			const img = el("img", "icon");
			img.src = iconUrl(item.icon);
			img.onerror = () => {
				img.remove();
				addName(tile, item.name);
			};
			tile.appendChild(img);
		} else {
			addName(tile, item.name);
		}
		if (opts.kind) tile.appendChild(el("div", "kind", opts.kind));
		if (opts.count > 1) tile.appendChild(el("div", "count", String(opts.count)));
		if (opts.equipped) tile.classList.add("equipped");
	}

	// the name, its font shrunk until its longest word fits the tile (down to 60%)
	function addName(tile, name) {
		const div = el("div", "name", name);
		tile.appendChild(div);
		requestAnimationFrame(() => {
			const base = parseFloat(getComputedStyle(div).fontSize);
			let size = base;
			while (size > base * 0.6 && (div.scrollWidth > div.clientWidth + 1 || div.scrollHeight > div.clientHeight + 1)) {
				size -= base * 0.05;
				div.style.fontSize = size + "px";
			}
		});
	}

	function equippedItem(box) {
		if (!box.name) return null;
		return { name: box.name, tier: box.tier, icon: box.icon, formID: box.formID, listIndex: box.listIndex };
	}

	function othersCount(box) {
		return box.items.filter((it) => !it.equipped).length;
	}

	// ---- the boxes

	function buildBoxes() {
		boxesRoot.textContent = "";
		tiles.length = 0;
		for (let i = 0; i < 10; i++) {
			const tile = el("div", "tile");
			const label = el("div", "label");
			const others = el("div", "others");
			tile.addEventListener("mouseenter", () => onBoxEnter(i));
			tile.addEventListener("mouseleave", () => {
				overBox = false;
				scheduleClose();
			});
			tile.addEventListener("mousedown", (ev) => {
				if (ev.button === 2) unequipBox(i);
				else if (ev.button === 0) openGrid(i);
			});
			tile.addEventListener("contextmenu", (ev) => ev.preventDefault());
			boxesRoot.append(label, tile, others);
			tiles.push({ tile, label, others });
		}
	}

	function renderBoxes() {
		const L = state.layout;
		const s = scale();
		document.documentElement.style.setProperty("--s", s + "px");
		document.documentElement.style.setProperty("--box", String(L.boxSize));
		document.documentElement.style.setProperty("--empty-alpha", String(L.boxOpacity));
		state.boxes.forEach((box, i) => {
			const t = tiles[i];
			const r = boxRect(i);
			place(t.tile, r);
			fillTile(t.tile, box.available ? equippedItem(box) : null, {
				slot: box.available ? box.label : box.note || box.label,
				unavailable: !box.available,
			});
			if (openBox === i) t.tile.classList.add("open");

			t.label.classList.toggle("hidden", !L.showLabels);
			t.label.textContent = box.label;
			t.label.style.top = r.top - 14 * s + "px";
			t.label.style.left = box.left ? r.left + "px" : "";
			t.label.style.right = box.left ? "" : window.innerWidth - (r.left + r.width) + "px";

			const n = box.available ? othersCount(box) : 0;
			t.others.classList.toggle("hidden", !L.showCounts || n === 0);
			t.others.textContent = "+" + n;
			t.others.style.top = r.top + r.height - 15 * s + "px";
			if (box.left) {
				t.others.style.left = "";
				t.others.style.right = window.innerWidth - r.left + 5 * s + "px";
			} else {
				t.others.style.right = "";
				t.others.style.left = r.left + r.width + 5 * s + "px";
			}
		});
	}

	function onBoxEnter(i) {
		overBox = true;
		clearTimeout(closeTimer);
		openGrid(i);
		const box = state.boxes[i];
		if (box.available && box.name) {
			showCard({ formID: box.formID, listIndex: box.listIndex, name: box.name, tier: box.tier, icon: box.icon }, i,
				i === POWER_BOX ? "" : "Right-click to take it off");
		} else {
			hideCard();
		}
	}

	function unequipBox(i) {
		const box = state.boxes[i];
		if (i === POWER_BOX || !box.available || !box.name) return;
		send(`unequip ${i} ${box.formID} ${box.listIndex}`);
	}

	// ---- the grid: everything else that fits the hovered box, on the column's outer side

	function openGrid(i) {
		const box = state.boxes[i];
		if (!box.available) {
			closeGrid();
			return;
		}
		if (openBox !== i) gridScroll = 0;
		openBox = i;
		tiles.forEach((t, j) => t.tile.classList.toggle("open", j === i));
		renderGrid();
	}

	function closeGrid() {
		openBox = -1;
		grid.classList.add("hidden");
		tiles.forEach((t) => t.tile.classList.remove("open"));
	}

	function scheduleClose() {
		clearTimeout(closeTimer);
		closeTimer = setTimeout(() => {
			if (!overBox && !overGrid) {
				closeGrid();
				hideCard();
			}
		}, CLOSE_DELAY);
	}

	function canUnequip(item) {
		return item.equipped && openBox !== POWER_BOX && item.kind === "item";
	}

	function renderGrid() {
		if (openBox < 0 || !state) return;
		const L = state.layout;
		const box = state.boxes[openBox];
		const items = box.items;
		const s = scale();
		const cell = L.boxSize * L.cellScale * s;
		const gap = 6 * s;
		const cols = Math.max(1, L.gridColumns);
		const rows = Math.max(1, Math.ceil(items.length / cols));
		const visible = Math.min(rows, Math.max(1, L.gridRows));
		gridScroll = Math.max(0, Math.min(gridScroll, rows - visible));

		$(".grid-title", grid).textContent = box.label;
		$(".grid-count", grid).textContent = items.length === 1 ? "1 item" : items.length + " items";
		gridCells.textContent = "";

		if (items.length === 0) {
			gridCells.style.width = cols * cell + (cols - 1) * gap + "px";
			gridCells.style.height = "";
			gridCells.appendChild(el("div", "grid-empty", "Nothing else fits here."));
		} else {
			gridCells.style.width = cols * cell + (cols - 1) * gap + "px";
			gridCells.style.height = visible * cell + (visible - 1) * gap + "px";
			const first = gridScroll * cols;
			const last = Math.min(items.length, first + visible * cols);
			for (let n = first; n < last; n++) {
				const item = items[n];
				const k = n - first;
				const tile = el("div", "tile");
				place(tile, { left: (k % cols) * (cell + gap), top: Math.floor(k / cols) * (cell + gap), width: cell, height: cell });
				tile.style.setProperty("--box", String(L.boxSize * L.cellScale));
				fillTile(tile, item, {
					count: item.count,
					equipped: item.equipped,
					kind: item.kind === "spell" ? "Spell" : item.kind === "shout" ? "Shout" : "",
				});
				tile.addEventListener("mouseenter", () => {
					let hint = item.equipped ? (canUnequip(item) ? "Equipped. Right-click to take it off" : "Equipped") : "Click to equip";
					if (item.count > 1) hint = `You have ${item.count}. ${hint}`;
					showCard(item, openBox, hint);
				});
				tile.addEventListener("mousedown", (ev) => {
					if (ev.button === 0 && !item.equipped) send(`equip ${openBox} ${item.formID} ${item.listIndex}`);
					else if (ev.button === 2 && canUnequip(item)) send(`unequip ${openBox} ${item.formID} ${item.listIndex}`);
				});
				tile.addEventListener("contextmenu", (ev) => ev.preventDefault());
				gridCells.appendChild(tile);
			}
		}
		const more = $(".grid-more", grid);
		more.textContent = rows > visible ? `Scroll for more (${gridScroll + 1}-${gridScroll + visible} of ${rows} rows)` : "";
		more.classList.toggle("hidden", rows <= visible);

		// beside the box, away from the character, kept on screen
		grid.classList.remove("hidden");
		const r = boxRect(openBox);
		const w = grid.offsetWidth;
		const h = grid.offsetHeight;
		let left = box.left ? r.left - 10 * s - w : r.left + r.width + 10 * s;
		left = Math.max(4, Math.min(left, window.innerWidth - w - 4));
		let top = Math.max(4, Math.min(r.top - 34 * s, window.innerHeight - h - 4));
		grid.style.left = left + "px";
		grid.style.top = top + "px";
	}

	grid.addEventListener("mouseenter", () => {
		overGrid = true;
		clearTimeout(closeTimer);
	});
	grid.addEventListener("mouseleave", () => {
		overGrid = false;
		scheduleClose();
	});

	// ---- the card: on the character's side of the column, so it doesn't cover the grid

	function cardKey(formID, listIndex) {
		return formID + ":" + listIndex;
	}

	function showCard(item, box, hint) {
		cardFor = { formID: item.formID, listIndex: item.listIndex, box: box, hint: hint, item: item };
		const key = cardKey(item.formID, item.listIndex);
		if (!cards.has(key)) send(`card ${item.formID} ${item.listIndex}`);
		renderCard();
	}

	function hideCard() {
		cardFor = null;
		card.classList.add("hidden");
	}

	const BARS = { Damage: 30, Armor: 50 };

	function renderCard() {
		if (!cardFor || !state) return;
		const item = cardFor.item;
		const data = cards.get(cardKey(cardFor.formID, cardFor.listIndex));
		const tier = data ? data.tier : item.tier || 0;
		card.className = "t" + tier;
		card.textContent = "";

		const head = el("div", "head");
		if (state.layout.showIcons && item.icon) {
			const img = el("img");
			img.src = iconUrl(item.icon);
			img.onerror = () => img.remove();
			head.appendChild(img);
		}
		const words = el("div", "words");
		words.appendChild(el("div", "title", data ? data.name || item.name : item.name));
		const type = el("div", "type");
		type.appendChild(el("span", "", data ? data.type || "" : ""));
		type.appendChild(el("span", "", data ? data.tierName : ""));
		words.appendChild(type);
		head.appendChild(words);
		card.appendChild(head);

		const body = el("div", "body");
		if (data) {
			for (const [label, value] of data.stats) {
				const row = el("div", "stat");
				row.appendChild(el("span", "", label));
				const bar = el("div", BARS[label] ? "bar" : "");
				if (BARS[label]) {
					const fill = el("i");
					fill.style.width = Math.min(100, (parseFloat(value) / BARS[label]) * 100) + "%";
					bar.appendChild(fill);
				}
				row.appendChild(bar);
				row.appendChild(el("b", "", value));
				body.appendChild(row);
			}
			for (const effect of data.effects) {
				const perk = el("div", "perk");
				perk.appendChild(el("div", "glyph"));
				perk.appendChild(el("div", "", effect));
				body.appendChild(perk);
			}
			if (data.description) body.appendChild(el("div", "desc", data.description));
		} else {
			body.appendChild(el("div", "hintline", "..."));
		}
		if (cardFor.hint) body.appendChild(el("div", "hintline", cardFor.hint));
		card.appendChild(body);

		card.classList.remove("hidden");
		const s = scale();
		const r = boxRect(cardFor.box);
		const left = state.boxes[cardFor.box].left;
		const w = card.offsetWidth;
		const h = card.offsetHeight;
		let x = left ? r.left + r.width + 14 * s : r.left - 14 * s - w;
		x = Math.max(4, Math.min(x, window.innerWidth - w - 4));
		const y = Math.max(4, Math.min(r.top - 10 * s, window.innerHeight - h - 4));
		card.style.left = x + "px";
		card.style.top = y + "px";
	}

	// ---- input

	window.addEventListener(
		"wheel",
		(ev) => {
			ev.preventDefault();
			const dir = ev.deltaY < 0 ? -1 : 1;
			if (overGrid && openBox >= 0) {
				gridScroll += dir;
				renderGrid();
			} else {
				wheelZoom(-dir);
			}
		},
		{ passive: false }
	);

	let lastZoom = 0;
	function wheelZoom(dir) {
		const now = performance.now();
		if (now - lastZoom < 40) return;
		lastZoom = now;
		send(`zoom ${dir > 0 ? 1 : -1}`);
	}

	window.addEventListener("keydown", (ev) => {
		if (ev.key === "Tab") {
			ev.preventDefault();
			send("close");
		}
	});
	window.addEventListener("contextmenu", (ev) => ev.preventDefault());
	window.addEventListener("resize", () => {
		if (state) {
			renderBoxes();
			renderGrid();
			renderCard();
		}
	});
	document.addEventListener("visibilitychange", () => {
		if (document.visibilityState !== "visible") {
			closeGrid();
			hideCard();
			cards.clear();
		}
	});

	// ---- from the plugin

	function onState(text) {
		try {
			state = JSON.parse(text);
		} catch (e) {
			console.error("ecm_state isn't JSON", e);
			return;
		}
		if (!tiles.length) buildBoxes();
		cards.clear(); // an equip can change what a copy is
		renderBoxes();
		if (openBox >= 0) renderGrid();
		if (cardFor) {
			send(`card ${cardFor.formID} ${cardFor.listIndex}`);
			renderCard();
		}
	}

	function onCard(text) {
		let data;
		try {
			data = JSON.parse(text);
		} catch (e) {
			console.error("ecm_card isn't JSON", e);
			return;
		}
		cards.set(cardKey(data.formID, data.listIndex), data);
		if (cardFor && cardFor.formID === data.formID && cardFor.listIndex === data.listIndex) renderCard();
	}

	// the plugin's per-frame work rides on the page's frames while the page holds the input
	function frame() {
		if (document.visibilityState === "visible") send("frame");
		requestAnimationFrame(frame);
	}

	if (ML) {
		ML.on("ecm_state", onState);
		ML.on("ecm_card", onCard);
		send("ready");
		requestAnimationFrame(frame);
	} else {
		window.ECM_DEMO = { onState, onCard }; // for a look in a browser: see demo.js
		const demo = document.createElement("script");
		demo.src = "demo.js";
		document.body.appendChild(demo);
	}
})();
