/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The panels of the ETF2L plugins: menus with the same keys everywhere.
 * Items are on 1 to 8, 9 is Next while there is a next page, and 0 is
 * Previous from the second page on and Back or Exit on the first: Back to
 * the panel this one was opened from, to the ETF2L menu for a first panel
 * opened from one of its entries, or to where the plugin's back callback
 * leads; Exit when there is nothing to go back to. A first panel shown
 * later may lead back to the ETF2L menu as well (BackToMenu).
 *
 * A plugin builds an ETF2LPanel with a title, text lines and items and
 * shows it to a client; the panel then belongs to the client's stack of
 * open panels, which the include keeps per plugin, and is deleted when it
 * leaves it. A panel shown while an item of the plugin's panel is being
 * selected is a child of that panel, any other a new stack; Show's place
 * says so explicitly. Redraw replaces the panel on top of the stack with a
 * new version of it, at the same page, for panels that change while they
 * are open.
 *
 * Text lines above the first item are shown on every page, those between
 * items on the page of the item after them, those after the last item on
 * its page. A page holds at most 8 items, fewer when its lines would not fit
 * in the 512 bytes of a radio menu. A page that does not fit even with a
 * single item is an error.
 *
 * A panel may instead put every item on a fixed key, leaving the keys
 * between them empty; it has a single page then. A panel may also hide its
 * 0 key, so that it has no Back or Exit.
 */

// no critic (ProhibitLongFiles) - the client's panel stacks are static to this file, so that each plugin keeps its own; a second file could reach them only through stocks every plugin would see

#if defined _etf2l_panel_included
#endinput
#endif
#define _etf2l_panel_included

#define ETF2L_PANEL_ID_LENGTH 32
#define ETF2L_PANEL_TEXT_LENGTH 128
#define ETF2L_PANEL_ITEMS_PER_PAGE 8
#define ETF2L_PANEL_KEY_NEXT 9
// The key the client presses as 0.
#define ETF2L_PANEL_KEY_ZERO 10
// The bytes of a radio menu's text, with the title and without the NUL.
#define ETF2L_PANEL_MENU_BYTES 511
// The bytes of an item's line besides its label: "->", "1. " and "\n".
#define ETF2L_PANEL_ITEM_BYTES 6

// How often a new stack closes the panels that close callbacks showed
// meanwhile before it gives up.
#define ETF2L_PANEL_CLOSE_ROUNDS 4

// Why a panel left the client's stack.
enum ETF2LPanelCloseReason {
	// An item was selected and the plugin showed no panel after it.
	ETF2LPanelClose_Selected = 0,
	// 0 on the first page of a first panel with nothing to go back to.
	ETF2LPanelClose_Exit,
	// 0 on the first page, back to the panel before, the ETF2L menu or the
	// back callback.
	ETF2LPanelClose_Back,
	// Another menu or a new first panel took its place.
	ETF2LPanelClose_Interrupted,
	ETF2LPanelClose_Timeout,
	ETF2LPanelClose_Disconnected
};

// Where Show puts a panel.
enum ETF2LPanelPlace {
	// A child while an item of the plugin's panel is being selected, else a
	// new stack.
	ETF2LPanelPlace_Auto = 0,
	// A new stack: the client's open panels of the plugin are closed.
	ETF2LPanelPlace_Root,
	// On top of the client's stack, Back leading to the panel below; a new
	// stack when the client has none.
	ETF2LPanelPlace_Child
};

/**
 * Called when a client selected an item.
 *
 * @param client     Client index.
 * @param panelId    The panel's id.
 * @param itemId     The item's id.
 */
typedef ETF2LPanelSelect = function void (int client, const char[] panelId, const char[] itemId);

/**
 * Called when a panel left the client's stack, before it is deleted.
 *
 * @param client     Client index.
 * @param panelId    The panel's id.
 * @param reason     Why it left.
 */
typedef ETF2LPanelClose = function void (int client, const char[] panelId, ETF2LPanelCloseReason reason);

/**
 * Called when a client pressed Back on the first page of a first panel
 * that has a back callback, after the panel was closed.
 *
 * @param client     Client index.
 * @param panelId    The panel's id.
 */
typedef ETF2LPanelBack = function void (int client, const char[] panelId);

enum ETF2LPanelRowKind {
	ETF2LPanelRow_Header = 0,
	ETF2LPanelRow_Text,
	ETF2LPanelRow_Item
};

// The first row of a panel is its header (id, title, callbacks, time and
// the page shown), every other one a text line or an item.
enum struct ETF2LPanelRow {
	ETF2LPanelRowKind kind;
	char id[ETF2L_PANEL_ID_LENGTH];
	char text[ETF2L_PANEL_TEXT_LENGTH];
	bool disabled;
	// An item's fixed key, 0 for the next free one.
	int key;
	// The header's: whether 0 is hidden, and whether 0 of a first panel
	// leads back to the ETF2L menu.
	bool zeroHidden;
	bool backToMenu;
	Function onSelect;
	Function onClose;
	Function onBack;
	int time;
	int page;
}

// Each client's open panels of this plugin, the shown one last; null while
// there are none.
static ArrayList s_PanelStacks[MAXPLAYERS + 1];
// The user id the stack belongs to, so that the next client in a slot does
// not inherit it.
static int s_PanelStackUsers[MAXPLAYERS + 1];
// Whether the first panel of the stack leads back to the ETF2L menu: it was
// opened from an entry of the menu, or asked to (BackToMenu).
static bool s_PanelFromMenu[MAXPLAYERS + 1];
// Whether the top panel is on the client's screen.
static bool s_PanelOpen[MAXPLAYERS + 1];
// True while a panel of ours replaces the one on the screen, whose cancel
// is then no close.
static bool s_PanelSending[MAXPLAYERS + 1];
// True while an item's callback runs, and whether it showed a panel.
static bool s_PanelSelecting[MAXPLAYERS + 1];
static bool s_PanelShownWhileSelecting[MAXPLAYERS + 1];

methodmap ETF2LPanel < ArrayList {
	/**
	 * A new panel.
	 *
	 * @param id         Its id, given to the callbacks, at most 31
	 *                   characters.
	 * @param onSelect   Called for a selected item without a callback of its
	 *                   own.
	 * @error            Empty or too long id.
	 */
	public ETF2LPanel(const char[] id, ETF2LPanelSelect onSelect = INVALID_FUNCTION) {
		int length = strlen(id);
		if (length == 0 || length >= ETF2L_PANEL_ID_LENGTH) {
			ThrowError("A panel id has 1 to %d characters, \"%s\" has %d", ETF2L_PANEL_ID_LENGTH - 1, id, length);
		}
		ArrayList rows = new ArrayList(sizeof(ETF2LPanelRow));
		ETF2LPanelRow header;
		header.kind = ETF2LPanelRow_Header;
		strcopy(header.id, sizeof(header.id), id);
		header.onSelect = onSelect;
		header.onClose = INVALID_FUNCTION;
		header.onBack = INVALID_FUNCTION;
		header.time = MENU_TIME_FOREVER;
		rows.PushArray(header);
		return view_as<ETF2LPanel>(rows);
	}

	/**
	 * The panel's id.
	 */
	public void GetId(char[] id, int maxlength) {
		ETF2LPanelRow header;
		this.GetArray(0, header);
		strcopy(id, maxlength, header.id);
	}

	/**
	 * Sets the title, formatted.
	 */
	public void SetTitle(const char[] format, any ...) {
		ETF2LPanelRow header;
		this.GetArray(0, header);
		VFormat(header.text, sizeof(header.text), format, 3);
		this.SetArray(0, header);
	}

	/**
	 * Adds a text line, formatted.
	 */
	public void AddText(const char[] format, any ...) {
		ETF2LPanelRow row;
		row.kind = ETF2LPanelRow_Text;
		VFormat(row.text, sizeof(row.text), format, 3);
		row.onSelect = INVALID_FUNCTION;
		row.onClose = INVALID_FUNCTION;
		row.onBack = INVALID_FUNCTION;
		this.PushArray(row);
	}

	/**
	 * Adds an item.
	 *
	 * @param id         Its id, given to the select callback, at most 31
	 *                   characters.
	 * @param label      Its text.
	 * @param disabled   Shown greyed out; it cannot be selected.
	 * @param onSelect   Called when it is selected, instead of the panel's
	 *                   select callback.
	 * @error            Too long id.
	 */
	public void AddItem(const char[] id, const char[] label, bool disabled = false,
	                    ETF2LPanelSelect onSelect = INVALID_FUNCTION) {
		int length = strlen(id);
		if (length >= ETF2L_PANEL_ID_LENGTH) {
			ThrowError("An item id has at most %d characters, \"%s\" has %d", ETF2L_PANEL_ID_LENGTH - 1, id, length);
		}
		ETF2LPanelRow row;
		row.kind = ETF2LPanelRow_Item;
		strcopy(row.id, sizeof(row.id), id);
		strcopy(row.text, sizeof(row.text), label);
		row.disabled = disabled;
		row.onSelect = onSelect;
		row.onClose = INVALID_FUNCTION;
		row.onBack = INVALID_FUNCTION;
		this.PushArray(row);
	}

	/**
	 * Adds an item on a fixed key. A panel with one item on a fixed key has
	 * all of them on fixed keys, in rising order, and a single page.
	 *
	 * @param key        Its key, 1 to 8.
	 * @param id         Its id, given to the select callback, at most 31
	 *                   characters.
	 * @param label      Its text.
	 * @param disabled   Shown greyed out; it cannot be selected.
	 * @param onSelect   Called when it is selected, instead of the panel's
	 *                   select callback.
	 * @error            A key outside 1 to 8, or too long id.
	 */
	public void AddItemOnKey(int key, const char[] id, const char[] label, bool disabled = false,
	                         ETF2LPanelSelect onSelect = INVALID_FUNCTION) {
		if (key < 1 || key > ETF2L_PANEL_ITEMS_PER_PAGE) {
			ThrowError("Item \"%s\" is on key %d, a fixed key is 1 to %d", id, key, ETF2L_PANEL_ITEMS_PER_PAGE);
		}
		this.AddItem(id, label, disabled, onSelect);
		this.Set(this.Length - 1, key, ETF2LPanelRow::key);
	}

	/**
	 * Hides the 0 key on the first page: the panel has no Back or Exit and
	 * stays until the plugin replaces or closes it.
	 */
	public void HideZeroKey() {
		this.Set(0, true, ETF2LPanelRow::zeroHidden);
	}

	/**
	 * Makes 0 on the first page Back to the ETF2L menu when the panel is the
	 * first of the stack, as for a panel shown from an entry's select
	 * callback: for a panel shown later that continues what the client
	 * opened from the menu. Without the ETF2L plugin running, 0 is Exit
	 * then. A back callback (OnBack) goes first.
	 */
	public void BackToMenu() {
		this.Set(0, true, ETF2LPanelRow::backToMenu);
	}

	/**
	 * Sets the callback for when the panel leaves the client's stack.
	 */
	public void OnClose(ETF2LPanelClose onClose) {
		ETF2LPanelRow header;
		this.GetArray(0, header);
		header.onClose = onClose;
		this.SetArray(0, header);
	}

	/**
	 * Sets where Back leads from the first page of the panel when it is the
	 * first of the stack: 0 is Back then, also without the ETF2L menu.
	 */
	public void OnBack(ETF2LPanelBack onBack) {
		ETF2LPanelRow header;
		this.GetArray(0, header);
		header.onBack = onBack;
		this.SetArray(0, header);
	}

	/**
	 * Seconds the panel stays open, MENU_TIME_FOREVER (the default) until it
	 * is closed.
	 */
	property int Time {
		public get() {
			ETF2LPanelRow header;
			this.GetArray(0, header);
			return header.time;
		}
		public set(int seconds) {
			ETF2LPanelRow header;
			this.GetArray(0, header);
			header.time = seconds;
			this.SetArray(0, header);
		}
	}

	/**
	 * The number of items.
	 */
	property int ItemCount {
		public get() {
			return ETF2L_CountPanelItems(this);
		}
	}

	/**
	 * Shows the panel to a client. The panel belongs to the client's stack
	 * from now on and is deleted when it leaves it, or at once when it could
	 * not be shown or on an error; do not use or delete it afterwards.
	 *
	 * @param client     Client index.
	 * @param place      A child or a new stack, see ETF2LPanelPlace.
	 * @return           False when it could not be shown (a fake client, or
	 *                   SourceMod refused to display it); the client's
	 *                   panels of the plugin are closed then.
	 * @error            Invalid client index, client not in game, an item
	 *                   without a select callback on a panel without one, or
	 *                   a page longer than a radio menu can show (the
	 *                   client's panels of the plugin are closed then), or
	 *                   close callbacks that keep showing panels while a new
	 *                   stack replaces them.
	 */
	public bool Show(int client, ETF2LPanelPlace place = ETF2LPanelPlace_Auto) {
		ETF2LPanel panel = this;
		ETF2L_CheckPanel(client, panel);
		if (IsFakeClient(client)) {
			delete panel;
			return false;
		}
		ArrayList stack = ETF2L_GetPanelStack(client);
		bool isChild = stack.Length > 0 &&
			(place == ETF2LPanelPlace_Child || (place == ETF2LPanelPlace_Auto && s_PanelSelecting[client]));
		if (!isChild) {
			if (!ETF2L_ClosePanelsForNewStack(client)) {
				delete panel;
				ThrowError("The close callbacks of client %d's panels keep showing new ones", client);
			}
			stack = ETF2L_GetPanelStack(client);
			s_PanelFromMenu[client] = panel.Get(0, ETF2LPanelRow::backToMenu) ||
				(ETF2L_IsPluginNativeAvailable("ETF2L_CameFromMenu") && ETF2L_CameFromMenu(client));
		}
		stack.Push(panel);
		if (s_PanelSelecting[client]) {
			s_PanelShownWhileSelecting[client] = true;
		}
		return ETF2L_SendTopPanel(client);
	}

	/**
	 * Replaces the panel on top of the client's stack, which must have the
	 * same id and be open or have an item being selected, with this one, at
	 * the same page. The panel belongs to the stack from now on, as with
	 * Show, and is deleted at once when nothing was replaced or on an error.
	 *
	 * @return           False when the client has no such panel open.
	 * @error            Invalid client index, client not in game, or a page
	 *                   longer than a radio menu can show (the client's
	 *                   panels of the plugin are closed then).
	 */
	public bool Redraw(int client) {
		ETF2LPanel panel = this;
		ETF2L_CheckPanel(client, panel);
		ArrayList stack = ETF2L_GetPanelStack(client);
		bool isReplaceable = stack.Length > 0 && (s_PanelOpen[client] || s_PanelSelecting[client]);
		ETF2LPanel top = isReplaceable ? view_as<ETF2LPanel>(stack.Get(stack.Length - 1)) : null;
		ETF2LPanelRow header;
		panel.GetArray(0, header);
		ETF2LPanelRow topHeader;
		if (top != null) {
			top.GetArray(0, topHeader);
		}
		if (top == null || !StrEqual(header.id, topHeader.id)) {
			delete panel;
			return false;
		}
		header.page = topHeader.page;
		panel.SetArray(0, header);
		stack.Set(stack.Length - 1, panel);
		delete top;
		if (s_PanelSelecting[client]) {
			s_PanelShownWhileSelecting[client] = true;
		}
		return ETF2L_SendTopPanel(client);
	}
}

/**
 * Whether the client has a panel of the calling plugin on the screen.
 */
stock bool ETF2L_IsPanelOpen(int client) {
	return s_PanelOpen[client] && s_PanelStacks[client] != null && s_PanelStackUsers[client] == GetClientUserId(client);
}

/**
 * Closes the client's panels of the calling plugin, as if another menu had
 * taken their place; their close callbacks are called.
 */
stock void ETF2L_ClosePanels(int client, ETF2LPanelCloseReason reason = ETF2LPanelClose_Interrupted) {
	ArrayList stack = s_PanelStacks[client];
	if (stack == null) {
		return;
	}
	// A close callback may show a panel, which starts a new stack.
	s_PanelStacks[client] = null;
	s_PanelFromMenu[client] = false;
	s_PanelOpen[client] = false;
	for (int i = stack.Length - 1; i >= 0; i--) {
		ETF2LPanel panel = stack.Get(i);
		ETF2L_CallPanelClose(client, panel, reason);
		delete panel;
	}
	delete stack;
}

// Closes the client's panels for a new stack. A close callback may show a
// panel, which starts a stack the new one replaces as well; false when they
// keep doing so.
static bool ETF2L_ClosePanelsForNewStack(int client) {
	for (int round = 0; round < ETF2L_PANEL_CLOSE_ROUNDS; round++) {
		ETF2L_ClosePanels(client, ETF2LPanelClose_Interrupted);
		if (s_PanelStacks[client] == null) {
			return true;
		}
	}
	return false;
}

/**
 * The text of a panel's navigation key for a client: the ETF2L plugin's
 * phrase in their language while it runs, English otherwise.
 */
stock void ETF2L_GetPanelLabelText(int client, ETF2LPanelLabel label, char[] text, int maxlength) {
	if (ETF2L_IsPluginNativeAvailable("ETF2L_GetPanelLabel")) {
		ETF2L_GetPanelLabel(client, label, text, maxlength);
		return;
	}
	static char english[][] = {"Back", "Exit", "Previous", "Next"};
	strcopy(text, maxlength, english[label]);
}

// Throws the error of a panel that cannot be shown to the client, after
// deleting it: Show and Redraw own the panel they are given.
static void ETF2L_CheckPanel(int client, ETF2LPanel panel) {
	char error[256];
	if (!ETF2L_FindPanelClientError(client, error, sizeof(error)) &&
	    !ETF2L_FindPanelRowsError(panel, error, sizeof(error))) {
		return;
	}
	delete panel;
	ThrowError("%s", error);
}

// Whether the client cannot be shown a panel, and why.
static bool ETF2L_FindPanelClientError(int client, char[] error, int maxlength) {
	if (client < 1 || client > MaxClients) {
		FormatEx(error, maxlength, "Invalid client index %d", client);
		return true;
	}
	if (!IsClientInGame(client)) {
		FormatEx(error, maxlength, "Client %d is not in game", client);
		return true;
	}
	return false;
}

// Whether the panel breaks a rule, and which: every item has a select
// callback, and either none or every item is on a fixed key, in rising
// order.
static bool ETF2L_FindPanelRowsError(ETF2LPanel panel, char[] error, int maxlength) {
	ETF2LPanelRow header;
	panel.GetArray(0, header);
	bool hasFixedKeys = ETF2L_HasFixedKeys(panel);
	int lastKey = 0;
	for (int i = 1; i < panel.Length; i++) {
		ETF2LPanelRow row;
		panel.GetArray(i, row);
		if (row.kind != ETF2LPanelRow_Item) {
			continue;
		}
		if (row.onSelect == INVALID_FUNCTION && header.onSelect == INVALID_FUNCTION) {
			FormatEx(error, maxlength, "Item \"%s\" of panel \"%s\" has no select callback, and neither has the panel",
			         row.id, header.id);
			return true;
		}
		if (!hasFixedKeys && row.key != 0) {
			FormatEx(error, maxlength,
			         "Item \"%s\" of panel \"%s\" is on key %d, but the panel's first item is on no fixed key",
			         row.id, header.id, row.key);
			return true;
		}
		if (hasFixedKeys && row.key <= lastKey) {
			FormatEx(error, maxlength,
			         "Item \"%s\" of panel \"%s\" needs a fixed key above %d, like every item of a panel with one",
			         row.id, header.id, lastKey);
			return true;
		}
		lastKey = row.key;
	}
	return false;
}

// Whether the panel's items are on fixed keys, by its first item.
static bool ETF2L_HasFixedKeys(ETF2LPanel panel) {
	for (int i = 1; i < panel.Length; i++) {
		if (panel.Get(i, ETF2LPanelRow::kind) == ETF2LPanelRow_Item) {
			return panel.Get(i, ETF2LPanelRow::key) != 0;
		}
	}
	return false;
}

// The client's stack, empty for a client who has none; a stack left by the
// client before in the slot is dropped without callbacks.
static ArrayList ETF2L_GetPanelStack(int client) {
	int userId = GetClientUserId(client);
	if (s_PanelStacks[client] != null && s_PanelStackUsers[client] != userId) {
		ArrayList old = s_PanelStacks[client];
		for (int i = 0; i < old.Length; i++) {
			ETF2LPanel panel = old.Get(i);
			delete panel;
		}
		delete old;
		s_PanelStacks[client] = null;
	}
	if (s_PanelStacks[client] == null) {
		s_PanelStacks[client] = new ArrayList();
		s_PanelStackUsers[client] = userId;
		s_PanelFromMenu[client] = false;
		s_PanelOpen[client] = false;
	}
	return s_PanelStacks[client];
}

static void ETF2L_CallPanelClose(int client, ETF2LPanel panel, ETF2LPanelCloseReason reason) {
	ETF2LPanelRow header;
	panel.GetArray(0, header);
	if (header.onClose == INVALID_FUNCTION) {
		return;
	}
	Call_StartFunction(null, header.onClose);
	Call_PushCell(client);
	Call_PushString(header.id);
	Call_PushCell(reason);
	Call_Finish();
}

static int ETF2L_CountPanelItems(ETF2LPanel panel) {
	int items = 0;
	for (int i = 1; i < panel.Length; i++) {
		if (panel.Get(i, ETF2LPanelRow::kind) == ETF2LPanelRow_Item) {
			items++;
		}
	}
	return items;
}

// The bytes a page needs besides its items: the title, the text lines
// shown on every page, the blank line and the keys 9 and 0.
static int ETF2L_PanelFrameBytes(int client, ETF2LPanel panel) {
	ETF2LPanelRow header;
	panel.GetArray(0, header);
	int bytes = header.text[0] == '\0' ? 0 : strlen(header.text) + 1;
	for (int i = 1; i < panel.Length; i++) {
		ETF2LPanelRow row;
		panel.GetArray(i, row);
		if (row.kind == ETF2LPanelRow_Item) {
			break;
		}
		bytes += strlen(row.text) + 1;
	}
	bytes += 2;
	char label[64];
	ETF2L_GetPanelLabelText(client, ETF2LPanelLabel_Next, label, sizeof(label));
	bytes += strlen(label) + ETF2L_PANEL_ITEM_BYTES;
	// The longest of what 0 may be, so that a page never depends on it.
	ETF2LPanelLabel zeroLabels[] = {ETF2LPanelLabel_Back, ETF2LPanelLabel_Exit, ETF2LPanelLabel_Previous};
	int zeroBytes = 0;
	for (int i = 0; i < sizeof(zeroLabels); i++) {
		ETF2L_GetPanelLabelText(client, zeroLabels[i], label, sizeof(label));
		int labelBytes = strlen(label) + ETF2L_PANEL_ITEM_BYTES;
		zeroBytes = labelBytes > zeroBytes ? labelBytes : zeroBytes;
	}
	return bytes + zeroBytes;
}

// The page of each row and the number of pages: an item's own, a text
// line's that of the item after it (of the last item when it follows the
// last), -1 for a text line above the first item, shown on every page. A
// page takes items while they fit in the radio menu, at least one and at
// most ETF2L_PANEL_ITEMS_PER_PAGE; a panel with fixed keys has one page.
// The text lines after the last item count as part of it.
static int ETF2L_LayOutPanelPages(int client, ETF2LPanel panel, int[] pages) {
	bool hasFixedKeys = ETF2L_HasFixedKeys(panel);
	int frameBytes = ETF2L_PanelFrameBytes(client, panel);
	int lastItem = panel.Length - 1;
	int trailingBytes = 0;
	for (; lastItem >= 1 && panel.Get(lastItem, ETF2LPanelRow::kind) != ETF2LPanelRow_Item; lastItem--) {
		ETF2LPanelRow row;
		panel.GetArray(lastItem, row);
		trailingBytes += strlen(row.text) + 1;
	}
	int pageBytes = frameBytes;
	int pendingBytes = 0;
	int items = 0;
	int page = 0;
	int itemsOnPage = 0;
	for (int i = 1; i < panel.Length; i++) {
		ETF2LPanelRow row;
		panel.GetArray(i, row);
		if (row.kind != ETF2LPanelRow_Item) {
			pages[i] = items == 0 ? -1 : -2;
			pendingBytes += items == 0 ? 0 : strlen(row.text) + 1;
			continue;
		}
		int itemBytes = pendingBytes + strlen(row.text) + ETF2L_PANEL_ITEM_BYTES;
		if (i == lastItem) {
			itemBytes += trailingBytes;
		}
		bool isPageFull = itemsOnPage == ETF2L_PANEL_ITEMS_PER_PAGE ||
			pageBytes + itemBytes > ETF2L_PANEL_MENU_BYTES;
		if (!hasFixedKeys && itemsOnPage > 0 && isPageFull) {
			page++;
			itemsOnPage = 0;
			pageBytes = frameBytes;
		}
		for (int text = i - 1; text >= 1 && pages[text] == -2; text--) {
			pages[text] = page;
		}
		pages[i] = page;
		itemsOnPage++;
		pageBytes += itemBytes;
		pendingBytes = 0;
		items++;
	}
	for (int text = panel.Length - 1; text >= 1 && pages[text] == -2; text--) {
		pages[text] = page;
	}
	return page + 1;
}

// The row of the item on a key of a page, -1 when there is none.
static int ETF2L_FindPanelItemRow(ETF2LPanel panel, const int[] pages, int page, int key) {
	bool hasFixedKeys = ETF2L_HasFixedKeys(panel);
	int itemKey = 0;
	for (int i = 1; i < panel.Length; i++) {
		if (panel.Get(i, ETF2LPanelRow::kind) != ETF2LPanelRow_Item || pages[i] != page) {
			continue;
		}
		itemKey = hasFixedKeys ? panel.Get(i, ETF2LPanelRow::key) : itemKey + 1;
		if (itemKey == key) {
			return i;
		}
	}
	return -1;
}

// What 0 is on the first page.
static ETF2LPanelLabel ETF2L_FirstPageZeroLabel(int client, ETF2LPanelRow header) {
	ArrayList stack = s_PanelStacks[client];
	bool canGoBack = stack.Length > 1 || header.onBack != INVALID_FUNCTION ||
		(s_PanelFromMenu[client] && ETF2L_IsPluginNativeAvailable("ETF2L_ShowMenu"));
	return canGoBack ? ETF2LPanelLabel_Back : ETF2LPanelLabel_Exit;
}

// Draws a text line and adds its bytes, the line and "\n", to bytes.
// SourceMod draws any length and cuts the menu off when it is sent.
static void ETF2L_DrawPanelText(Panel display, const char[] text, int &bytes) {
	display.DrawText(text);
	bytes += strlen(text) + 1;
}

// Draws an item on a key and adds its bytes to bytes: a disabled item has
// no "->".
static void ETF2L_DrawPanelKey(Panel display, int key, const char[] label, int style, int &bytes) {
	display.CurrentKey = key;
	display.DrawItem(label, style);
	bytes += strlen(label) + (style == ITEMDRAW_DISABLED ? ETF2L_PANEL_ITEM_BYTES - 2 : ETF2L_PANEL_ITEM_BYTES);
}

// The SourceMod panel of the page the top panel is at, and in bytes the
// length of the radio menu it makes.
static Panel ETF2L_RenderPanel(int client, ETF2LPanel panel, int &bytes) {
	ETF2LPanelRow header;
	panel.GetArray(0, header);
	int[] rowPages = new int[panel.Length];
	int pageCount = ETF2L_LayOutPanelPages(client, panel, rowPages);
	int page = header.page < pageCount ? header.page : pageCount - 1;
	if (page != header.page) {
		header.page = page;
		panel.SetArray(0, header);
	}

	Panel display = new Panel(); // no critic (ProhibitNativeMenus) - ETF2LPanel draws through it
	bytes = 0;
	if (header.text[0] != '\0') {
		display.SetTitle(header.text);
		bytes += strlen(header.text) + 1;
	}
	for (int i = 1; i < panel.Length; i++) {
		if (rowPages[i] == -1) {
			ETF2LPanelRow row;
			panel.GetArray(i, row);
			ETF2L_DrawPanelText(display, row.text, bytes);
		}
	}
	int key = 0;
	for (int i = 1; i < panel.Length; i++) {
		if (rowPages[i] != page) {
			continue;
		}
		ETF2LPanelRow row;
		panel.GetArray(i, row);
		if (row.kind == ETF2LPanelRow_Text) {
			ETF2L_DrawPanelText(display, row.text, bytes);
			continue;
		}
		key = row.key != 0 ? row.key : key + 1;
		ETF2L_DrawPanelKey(display, key, row.text, row.disabled ? ITEMDRAW_DISABLED : ITEMDRAW_DEFAULT, bytes);
	}

	ETF2L_DrawPanelText(display, " ", bytes);
	ETF2L_DrawPanelNavigation(client, display, header, page < pageCount - 1, bytes);
	return display;
}

// Draws the navigation keys of the page the header is at: 9 for Next when
// there is a next page, and 0 unless it is hidden on the first page.
static void ETF2L_DrawPanelNavigation(int client, Panel display, ETF2LPanelRow header, bool hasNextPage,
                                      int &bytes) {
	char label[64];
	if (hasNextPage) {
		ETF2L_GetPanelLabelText(client, ETF2LPanelLabel_Next, label, sizeof(label));
		ETF2L_DrawPanelKey(display, ETF2L_PANEL_KEY_NEXT, label, ITEMDRAW_DEFAULT, bytes);
	}
	if (header.page == 0 && header.zeroHidden) {
		return;
	}
	ETF2LPanelLabel zero = header.page > 0 ? ETF2LPanelLabel_Previous : ETF2L_FirstPageZeroLabel(client, header);
	ETF2L_GetPanelLabelText(client, zero, label, sizeof(label));
	ETF2L_DrawPanelKey(display, ETF2L_PANEL_KEY_ZERO, label, ITEMDRAW_DEFAULT, bytes);
}

// Sends the top panel of the client's stack; closes the stack when
// SourceMod refused it, and before the error when its page is longer than a
// radio menu, which SourceMod would cut off.
static bool ETF2L_SendTopPanel(int client) {
	ArrayList stack = s_PanelStacks[client];
	ETF2LPanel panel = stack.Get(stack.Length - 1);
	int bytes;
	Panel display = ETF2L_RenderPanel(client, panel, bytes);
	ETF2LPanelRow header;
	panel.GetArray(0, header);
	if (bytes > ETF2L_PANEL_MENU_BYTES) {
		delete display;
		ETF2L_ClosePanels(client, ETF2LPanelClose_Interrupted);
		ThrowError("Panel \"%s\" is longer than a menu can show: %d of %d bytes", header.id, bytes,
		           ETF2L_PANEL_MENU_BYTES);
	}

	s_PanelSending[client] = true;
	bool sent = display.Send(client, ETF2L_PanelHandler, header.time);
	s_PanelSending[client] = false;
	delete display;
	if (!sent) {
		ETF2L_ClosePanels(client, ETF2LPanelClose_Interrupted);
		return false;
	}
	s_PanelOpen[client] = true;
	return true;
}

static ETF2LPanelCloseReason ETF2L_CloseReasonOf(int cancel) {
	switch (cancel) {
		case MenuCancel_Disconnected: {
			return ETF2LPanelClose_Disconnected;
		}
		case MenuCancel_Timeout: {
			return ETF2LPanelClose_Timeout;
		}
	}
	return ETF2LPanelClose_Interrupted;
}

static int ETF2L_PanelHandler(Menu menu, MenuAction action, int client, int key) {
	if (action == MenuAction_Cancel) {
		if (!s_PanelSending[client]) {
			ETF2L_ClosePanels(client, ETF2L_CloseReasonOf(key));
		}
		return 0;
	}
	if (action != MenuAction_Select) {
		return 0;
	}
	s_PanelOpen[client] = false;
	ArrayList stack = s_PanelStacks[client];
	if (stack == null || stack.Length == 0) {
		return 0;
	}
	ETF2LPanel panel = stack.Get(stack.Length - 1);
	ETF2LPanelRow header;
	panel.GetArray(0, header);
	int[] rowPages = new int[panel.Length];
	int pageCount = ETF2L_LayOutPanelPages(client, panel, rowPages);
	// A client's 0 key sends "menuselect 10"; "menuselect 0" means the same.
	bool isZero = key == ETF2L_PANEL_KEY_ZERO || key == 0;
	if (isZero && header.page == 0 && header.zeroHidden) {
		ETF2L_SendTopPanel(client);
		return 0;
	}
	if (isZero) {
		ETF2L_PressPanelZero(client, panel, header);
		return 0;
	}
	if (key == ETF2L_PANEL_KEY_NEXT && header.page < pageCount - 1) {
		header.page++;
		panel.SetArray(0, header);
		ETF2L_SendTopPanel(client);
		return 0;
	}
	int rowIndex = ETF2L_FindPanelItemRow(panel, rowPages, header.page, key);
	ETF2L_SelectPanelItem(client, panel, header, rowIndex);
	return 0;
}

static void ETF2L_PressPanelZero(int client, ETF2LPanel panel, ETF2LPanelRow header) {
	if (header.page > 0) {
		header.page--;
		panel.SetArray(0, header);
		ETF2L_SendTopPanel(client);
		return;
	}
	ArrayList stack = s_PanelStacks[client];
	if (stack.Length > 1) {
		stack.Erase(stack.Length - 1);
		int parentLength = stack.Length;
		ETF2L_CallPanelClose(client, panel, ETF2LPanelClose_Back);
		delete panel;
		// The close callback may have closed the stack or shown a panel,
		// which is on the screen then; the parent is shown only otherwise.
		if (s_PanelStacks[client] == stack && stack.Length == parentLength) {
			ETF2L_SendTopPanel(client);
		}
		return;
	}

	bool toMenu = s_PanelFromMenu[client] && ETF2L_IsPluginNativeAvailable("ETF2L_ShowMenu");
	Function onBack = header.onBack;
	bool goesBack = onBack != INVALID_FUNCTION || toMenu;
	ETF2L_ClosePanels(client, goesBack ? ETF2LPanelClose_Back : ETF2LPanelClose_Exit);
	if (onBack != INVALID_FUNCTION) {
		Call_StartFunction(null, onBack);
		Call_PushCell(client);
		Call_PushString(header.id);
		Call_Finish();
		return;
	}
	if (toMenu) {
		ETF2L_ShowMenu(client);
	}
}

// Selects the item of a row; -1 or a disabled item only shows the panel
// again.
static void ETF2L_SelectPanelItem(int client, ETF2LPanel panel, ETF2LPanelRow header, int rowIndex) {
	ETF2LPanelRow row;
	if (rowIndex != -1) {
		panel.GetArray(rowIndex, row);
	}
	if (rowIndex == -1 || row.disabled) {
		ETF2L_SendTopPanel(client);
		return;
	}
	Function onSelect = row.onSelect != INVALID_FUNCTION ? row.onSelect : header.onSelect;

	s_PanelSelecting[client] = true;
	s_PanelShownWhileSelecting[client] = false;
	Call_StartFunction(null, onSelect);
	Call_PushCell(client);
	Call_PushString(header.id);
	Call_PushString(row.id);
	Call_Finish();
	s_PanelSelecting[client] = false;
	if (!s_PanelShownWhileSelecting[client] && IsClientInGame(client)) {
		ETF2L_ClosePanels(client, ETF2LPanelClose_Selected);
	}
}
