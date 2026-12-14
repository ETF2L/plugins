# etf2l: panels

`ETF2LPanel` is the menu every ETF2L plugin shows. All of them have the same keys, and Back always
leads to where the player came from. Plugins of this repository use only these panels, never
SourceMod's `Menu` or `Panel` directly (the pawncritic policy `ETF2L::ProhibitNativeMenus`).

The panel code is compiled into your plugin. It works without the `etf2l` plugin; with it, the
navigation keys are translated and a root panel opened from the ETF2L menu leads back to it.

## Contents

- [Words used on this page](#words-used-on-this-page)
- [The keys](#the-keys)
- [Building and showing a panel](#building-and-showing-a-panel)
- [Child panels and Back](#child-panels-and-back)
- [Text lines and paging](#text-lines-and-paging)
- [Fixed keys](#fixed-keys)
- [Panels that change while open](#panels-that-change-while-open)
- [Closing and the close reason](#closing-and-the-close-reason)
- [Reference](#reference)

## Words used on this page

A player's open panels of one plugin form a **stack**. The panel at the bottom is the **root
panel**, the first one shown. A panel opened from an item of another panel is a **child** on top
of it. Back on a child returns to the panel below it.

## The keys

| Key | Meaning |
|---|---|
| 1 to 8 | the items of the page |
| 9 | Next, while there is a next page |
| 0 | Previous from the second page on; on the first page Back, or Exit when there is nothing to go back to |

A disabled item is shown greyed out and cannot be selected: its key, like a key without an item,
shows the panel again. The labels Back, Exit, Previous and Next come from the `etf2l` plugin's
translations in the player's language (see
[Common behaviour](../../README.md#common-behaviour)), English without the plugin.

## Building and showing a panel

```sourcepawn
void ShowDemos(int client)
{
	ETF2LPanel panel = new ETF2LPanel("demos", Demos_OnSelect);
	panel.SetTitle("%T", "Demos title", client);
	panel.AddText("%T", "Newest first", client);
	panel.AddItem("upload", "Upload all", !CanUpload(client)); // disabled when the player may not
	panel.AddItem("delete", "Delete", false, Demos_OnDelete);  // an item with its own callback
	panel.Show(client);
}

void Demos_OnSelect(int client, const char[] panelId, const char[] itemId)
{
	if (StrEqual(itemId, "upload"))
	{
		UploadAll(client);
	}
}
```

The player sees:

```
Demos
Newest first
1. Upload all    (greyed out for a player who may not upload)
2. Delete

0. Exit
```

`Show` hands the panel over to the player's stack of panels. **Do not use or delete the panel
after `Show`.** It is deleted when it leaves the stack, or at once when it could not be shown or
`Show` threw an error. A panel you build but never show is yours to delete.

An item's own callback is called instead of the panel's. Every item needs one of the two, or `Show`
throws an error.

## Child panels and Back

A panel shown while one of your panel's items is being selected becomes a **child** of that panel.
Its 0 is **Back** to the parent:

```sourcepawn
// replaces Demos_OnSelect above
void Demos_OnSelect(int client, const char[] panelId, const char[] itemId)
{
	ETF2LPanel details = new ETF2LPanel("demo", Demo_OnSelect);
	details.SetTitle("%s", itemId);
	details.AddItem("upload", "Upload");
	details.Show(client); // 0 is Back to "demos"
}
```

Where Back leads on the first page of a panel:

| The panel is | Back leads to |
|---|---|
| a child | the panel it was opened from |
| a root panel opened from your ETF2L menu entry | the ETF2L menu |
| a root panel with `BackToMenu()` | the ETF2L menu |
| a root panel with an `OnBack` callback | wherever your callback leads |
| a root panel without any of these | nowhere: 0 is **Exit** |

`Show(client, ETF2LPanelPlace_Root)` always starts a new stack, closing the player's open panels of
your plugin with the reason `ETF2LPanelClose_Interrupted`. A panel a close callback shows meanwhile
is closed as well; when close callbacks still show panels after four rounds, `Show` throws an
error. `Show(client, ETF2LPanelPlace_Child)` puts the panel on top of the stack, or starts one
when the player has none. The default, `ETF2LPanelPlace_Auto`, picks child while an item of your
panel is being selected and root otherwise.

```sourcepawn
panel.OnBack(Demos_OnBack); // 0 on the first page is Back now, even without a parent

void Demos_OnBack(int client, const char[] panelId)
{
	ShowRecordingMenu(client);
}
```

A root panel you show later, outside your entry's select callback, no longer knows that the player
came from the ETF2L menu: a panel reopened after a reload, or shown when data the player waited for
has arrived. When it still continues what the player opened from the menu, `BackToMenu()` makes its
0 Back to the ETF2L menu. Only your plugin knows that, so it keeps that per player:

```sourcepawn
if (g_FromEtf2lMenu[client])
{
	panel.BackToMenu(); // 0 is Exit instead while the etf2l plugin does not run
}
panel.Show(client, ETF2LPanelPlace_Root);
```

A back callback (`OnBack`) goes first; on a child panel, 0 stays Back to its parent. The back
callback is called after the player's panels of your plugin were closed with the reason
`ETF2LPanelClose_Back`.

A selected item closes the whole stack of your plugin's panels for that player, child and parents
alike, each with the reason `ETF2LPanelClose_Selected`, unless the callback shows or redraws a
panel.

## Text lines and paging

- Text lines above the first item appear on every page.
- Text lines between items appear on the page of the item after them, text lines after the last
  item on its page.
- A page holds at most 8 items, fewer when the title, text, items and keys would not fit into the
  512 bytes of a TF2 radio menu. Long lists therefore page earlier.
- `panel.AddText(" ")` draws an empty line, useful to separate blocks.
- Titles, text lines and item labels are cut at 127 bytes.
- A page that does not fit a radio menu even with a single item makes `Show`, `Redraw` or the
  page turn throw "Panel ... is longer than a menu can show". The player's panels of your plugin
  are closed first, with the reason `ETF2LPanelClose_Interrupted`.

## Fixed keys

`AddItemOnKey(key, id, label, ...)` puts an item on a fixed key from 1 to 8. A panel with one such
item must have all its items on fixed keys, in rising order, and has a single page; `Show` throws
an error otherwise. Keys without an item are left out.

Fixed keys keep weapon keys safe. etf2l-pause puts its items on 6 to 8, so a player who presses 1
to 5 to switch weapons selects nothing:

```sourcepawn
panel.AddItemOnKey(6, "action", "Pause now");
panel.AddItemOnKey(8, "optout", "[X] Automatic pause if I disconnect");
panel.HideZeroKey(); // no Back or Exit: the panel stays until the plugin closes it
```

`HideZeroKey()` removes 0 from the first page. The panel stays open until your plugin replaces or
closes it.

## Panels that change while open

`panel.Redraw(client)` replaces the panel on top of the player's stack by this new version, on the
same page, when that panel has the same id and is open or has an item being selected. It does not
add a step to Back, so the player's Back still leads where it did. It returns false when there is
no such panel; the new panel is deleted then.

```sourcepawn
// once a second, for the players who have the progress panel open
ETF2LPanel panel = BuildProgressPanel(client);
if (!panel.Redraw(client))
{
	StopRefreshing(client);
}
```

`panel.Time` is the seconds a panel stays open. The default, `MENU_TIME_FOREVER`, keeps it open
until it is closed.

## Closing and the close reason

`panel.OnClose(callback)` is called when the panel leaves the stack, before it is deleted:

```sourcepawn
panel.OnClose(Demos_OnClose);

void Demos_OnClose(int client, const char[] panelId, ETF2LPanelCloseReason reason)
{
	if (reason == ETF2LPanelClose_Disconnected)
	{
		ForgetClient(client);
	}
}
```

| Reason | When |
|---|---|
| `ETF2LPanelClose_Selected` | An item was selected and no panel was shown after it; every panel of the stack is closed. |
| `ETF2LPanelClose_Exit` | 0 on the first page of a root panel with nothing to go back to. |
| `ETF2LPanelClose_Back` | 0 on the first page, back to the panel before, the ETF2L menu or the back callback. |
| `ETF2LPanelClose_Interrupted` | Another menu or a new root panel took its place, SourceMod refused to show it, a page was too long, or `ETF2L_ClosePanels` closed it with its default reason, which is this one. |
| `ETF2LPanelClose_Timeout` | Its `Time` ran out. |
| `ETF2LPanelClose_Disconnected` | The player left. |

`ETF2L_IsPanelOpen(client)` tells whether a panel of your plugin is on the player's screen.
`ETF2L_ClosePanels(client, reason)` closes all of them; their close callbacks are called.

## Reference

| Method or stock | Does |
|---|---|
| `new ETF2LPanel(id, onSelect = INVALID_FUNCTION)` | A new panel; the id (1 to 31 characters, an error otherwise) is passed to the callbacks. |
| `GetId(id, maxlength)` | The panel's id. |
| `SetTitle(format, ...)` | The title, formatted. |
| `AddText(format, ...)` | A text line, formatted. |
| `AddItem(id, label, disabled = false, onSelect = INVALID_FUNCTION)` | An item; the id has at most 31 characters, a longer one is an error. |
| `AddItemOnKey(key, id, label, disabled = false, onSelect = INVALID_FUNCTION)` | An item on key 1 to 8. |
| `HideZeroKey()` | No 0 on the first page. |
| `OnClose(callback)` | Called when the panel leaves the stack. |
| `OnBack(callback)` | Makes 0 Back on the first page of a root panel. |
| `BackToMenu()` | Makes 0 on the first page of a root panel Back to the ETF2L menu. |
| `Time` | Seconds the panel stays open. |
| `ItemCount` | The number of items. |
| `Show(client, place = ETF2LPanelPlace_Auto)` | Shows the panel (`ETF2LPanelPlace_Auto`, `_Root` or `_Child`); false when it could not (for bots, for example). A client index that is invalid or not in game is an error. |
| `Redraw(client)` | Replaces the panel on top of the stack if it has the same id and is open; false otherwise. |
| `ETF2L_IsPanelOpen(client)` | Whether a panel of your plugin is on the player's screen. |
| `ETF2L_ClosePanels(client, reason = ETF2LPanelClose_Interrupted)` | Closes the player's panels of your plugin. |
| `ETF2L_GetPanelLabelText(client, label, text, maxlength)` | The text of a navigation key in the player's language. |

The callback types:

```sourcepawn
typedef ETF2LPanelSelect = function void (int client, const char[] panelId, const char[] itemId);
typedef ETF2LPanelClose = function void (int client, const char[] panelId, ETF2LPanelCloseReason reason);
typedef ETF2LPanelBack = function void (int client, const char[] panelId);
```
