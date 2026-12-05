/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Tests of the panels of the include: pages, Back, Exit, child panels,
 * fixed keys, redraw, the close reasons and the mistakes Show refuses.
 */
// no critic (RequireTranslatedMessages, ProhibitRawOutput) - tests the message stocks with literal text

// ---------------------------------------------------------------- panels

public void Test_PanelFromAnEntryKnowsItCameFromTheMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Gamma");
	AssertEvent("gamma from-menu=1 shown=1");
}

public void Test_PanelFirstPageHasItemsNextAndBack() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Gamma");
	Assert.ClientMenu(kaiser, "Gamma\nAbove\n->1. Child\n->2. Item 2\n3. Item 3\n->4. Item 4\n");
	Assert.ClientMenu(kaiser, "->8. Item 8\n \n->9. Next\n->0. Back");
	char menu[MENU_LENGTH];
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.True(StrContains(menu, "Between") == -1 && StrContains(menu, "Item 9") == -1,
	            "nothing of the next page:\n%s", menu);
}

public void Test_PanelOpenedByCommandHasExit() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	AssertEvent("gamma by command shown=1");
	Assert.ClientMenu(kaiser, "->0. Exit");
}

public void Test_PanelNextPageHasItsTextAndPrevious() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenu(kaiser, 9);
	Assert.ClientMenu(kaiser, "Gamma\nAbove\nBetween\n->1. Item 9\n->2. Item 10\n \n->0. Previous");
}

public void Test_PanelPreviousGoesBackAPage() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenu(kaiser, 9);
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "->1. Child\n");
}

public void Test_DisabledItemCannotBeSelected() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenu(kaiser, 3);
	AssertNoEvent("item g3");
	Assert.ClientMenu(kaiser, "->1. Child\n", "the panel stays");
}

public void Test_SelectedItemCallsThePanelsCallbackAndCloses() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenuItem(kaiser, "Item 2");
	AssertEvent("panel gamma item g2 by kaiser");
	AssertEvent("closed gamma reason=0");
	Assert.False(HasMenu(kaiser), "closed");
}

public void Test_ItemOnTheSecondPageIsSelected() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenu(kaiser, 9);
	Runner.SelectMenuItem(kaiser, "Item 10");
	AssertEvent("panel gamma item g10 by kaiser");
}

public void Test_ItemCallbackOpensAChildPanelWithBack() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenuItem(kaiser, "Child");
	AssertEvent("child of gamma shown=1");
	AssertNoEvent("panel gamma item child");
	Assert.ClientMenu(kaiser, "Child panel\n->1. Child item\n \n->0. Back");
}

public void Test_BackOnAChildGoesToItsParent() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenuItem(kaiser, "Child");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed child reason=2");
	AssertNoEvent("closed gamma");
	Assert.ClientMenu(kaiser, "Gamma\nAbove\n->1. Child\n");
}

public void Test_ChildWhoseCloseCallbackClosesThePanelsGoesBackToNothing() {
	int kaiser = Runner.ConnectClient("kaiser");
	g_ClosePanelsOnChildBack = true;
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenuItem(kaiser, "Child");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed child reason=2;closed gamma reason=3");
	Assert.False(ETF2L_IsPanelOpen(kaiser), "no panel open");
}

public void Test_BackOnTheFirstPanelGoesToTheMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	Runner.SelectMenuItem(kaiser, "Gamma");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed gamma reason=2");
	Assert.ClientMenu(kaiser, PLAYER_MENU);
}

public void Test_PanelBackToMenuGoesToTheMenu() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma menu");
	AssertEvent("gamma back to menu shown=1");
	Assert.ClientMenu(kaiser, "->9. Next\n->0. Back");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed gamma reason=2");
	Assert.ClientMenu(kaiser, PLAYER_MENU);
}

public void Test_PanelBackToMenuOfAChildIsBackToItsParent() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	ETF2LPanel second = new ETF2LPanel("second", Panel_OnSelect);
	second.AddItem("s1", "Second item");
	second.BackToMenu();
	Assert.True(second.Show(kaiser, ETF2LPanelPlace_Child));
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "Gamma\nAbove\n->1. Child\n");
}

public void Test_PanelBackToMenuWithoutThePluginHasExit() {
	UnloadPlugin("etf2l");
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma menu");
	Assert.ClientMenu(kaiser, "->9. Next\n->0. Exit");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed gamma reason=1");
	Assert.False(HasMenu(kaiser), "closed");
	LoadPlugin("etf2l");
}

public void Test_ExitClosesThePanel() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed gamma reason=1");
	Assert.False(HasMenu(kaiser), "closed");
}

public void Test_ExitClosesEveryPanelOfTheStack() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenuItem(kaiser, "Child");
	Runner.SelectMenuItem(kaiser, "Child item");
	AssertEvent("panel child item c1 by kaiser");
	AssertEvent("closed child reason=0");
	AssertEvent("closed gamma reason=0");
}

public void Test_BackCallbackLeadsWhereThePluginSays() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LPanel panel = BuildGamma("Gamma");
	panel.OnBack(Panel_OnBack);
	Assert.True(panel.Show(kaiser), "shown");
	Assert.ClientMenu(kaiser, "->0. Back");
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed gamma reason=2");
	AssertEvent("back callback of gamma");
}

public void Test_PanelTimesOut() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LPanel panel = BuildGamma("Gamma");
	panel.Time = 5;
	Assert.Equal(panel.Time, 5);
	panel.Show(kaiser);
	Runner.Seconds(6.0);
	AssertEvent("closed gamma reason=4");
	Assert.False(HasMenu(kaiser), "closed");
}

public void Test_PanelOfALeavingClientCloses() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.Disconnect(kaiser);
	AssertEvent("closed gamma reason=5");
}

public void Test_AnotherMenuInterruptsThePanel() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.ClientCommand(kaiser, "sm_etf2l");
	AssertEvent("closed gamma reason=3");
}

public void Test_NewFirstPanelInterruptsTheOpenOnes() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.ClientCommand(kaiser, "test_gamma");
	AssertEvent("closed gamma reason=3");
	Assert.ClientMenu(kaiser, "->0. Exit", "the new one is a first panel");
}

public void Test_NewFirstPanelReplacesWhatACloseCallbackShowed() {
	int kaiser = Runner.ConnectClient("kaiser");
	g_ShowChildOnGammaInterrupted = true;
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.ClientCommand(kaiser, "test_gamma");
	AssertEvent("closed gamma reason=3;child of gamma shown=1;closed child reason=3;");
	Assert.ClientMenu(kaiser, "Gamma\nAbove\n->1. Child\n");
	g_ShowChildOnGammaInterrupted = false;
	Runner.SelectMenu(kaiser, 10);
	AssertEvent("closed child reason=3;gamma by command shown=1;closed gamma reason=1;");
}

public void Test_ChildPlaceStacksOutsideASelection() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	ETF2LPanel child = new ETF2LPanel("child", Panel_OnSelect);
	child.SetTitle("Child panel");
	child.AddItem("c1", "Child item");
	Assert.True(child.Show(kaiser, ETF2LPanelPlace_Child), "shown");
	Assert.ClientMenu(kaiser, "Child panel\n->1. Child item\n \n->0. Back");
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "Gamma\n");
}

public void Test_IsPanelOpenAndClosePanels() {
	int kaiser = Runner.ConnectClient("kaiser");
	Assert.False(ETF2L_IsPanelOpen(kaiser), "none yet");
	Runner.ClientCommand(kaiser, "test_gamma");
	Assert.True(ETF2L_IsPanelOpen(kaiser), "open");
	ETF2L_ClosePanels(kaiser);
	Assert.False(ETF2L_IsPanelOpen(kaiser), "closed");
	AssertEvent("closed gamma reason=3");
}

public void Test_RedrawReplacesTheOpenPanelAtItsPage() {
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Runner.SelectMenu(kaiser, 9);
	Assert.True(BuildGamma("Gamma redrawn").Redraw(kaiser), "redrawn");
	Assert.ClientMenu(kaiser, "Gamma redrawn\nAbove\nBetween\n->1. Item 9\n");
	AssertNoEvent("closed gamma");
}

public void Test_RedrawWithoutThatPanelOpenDoesNothing() {
	int kaiser = Runner.ConnectClient("kaiser");
	Assert.False(BuildGamma("Gamma redrawn").Redraw(kaiser), "nothing open");
	ETF2LPanel other = new ETF2LPanel("other", Panel_OnSelect);
	other.AddItem("o", "O");
	Runner.ClientCommand(kaiser, "test_gamma");
	Assert.False(other.Redraw(kaiser), "another id");
	Assert.ClientMenu(kaiser, "Gamma\n");
}

public void Test_FixedKeysWithoutZero() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LPanel panel = new ETF2LPanel("fixed", Panel_OnSelect);
	panel.SetTitle("Fixed");
	panel.AddItemOnKey(6, "f6", "Six");
	panel.AddItemOnKey(8, "f8", "Eight");
	panel.HideZeroKey();
	panel.OnClose(Panel_OnClose);
	Assert.Equal(panel.ItemCount, 2);
	Assert.True(panel.Show(kaiser), "shown");
	Assert.ClientMenu(kaiser, "Fixed\n->6. Six\n->8. Eight\n");
	Assert.Equal(Runner.ClientMenuKeys(kaiser), (1 << 5) | (1 << 7), "only keys 6 and 8");
	Runner.SelectMenu(kaiser, 7);
	Runner.SelectMenu(kaiser, 10);
	Assert.ClientMenu(kaiser, "Fixed\n", "an empty key and the hidden 0 keep it open");
	AssertNoEvent("closed fixed");
	Runner.SelectMenu(kaiser, 6);
	AssertEvent("panel fixed item f6 by kaiser");
}

public void Test_LongItemsTakeFewerPerPage() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LPanel panel = new ETF2LPanel("long", Panel_OnSelect);
	panel.SetTitle("Long");
	char label[ETF2L_PANEL_TEXT_LENGTH];
	for (int i = 0; i < 110; i++) {
		label[i] = 'x';
	}
	for (int i = 1; i <= 8; i++) {
		label[0] = '0' + i;
		panel.AddItem("l", label);
	}
	panel.Show(kaiser);
	char menu[MENU_LENGTH];
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.True(strlen(menu) < 512, "fits in a radio menu: %d bytes", strlen(menu));
	Assert.StrContains(menu, "->4. 4xxx");
	Assert.True(StrContains(menu, "->5.") == -1, "four to a page:\n%s", menu);
	Assert.StrContains(menu, "->9. Next\n->0. Exit", "SourceMod cut nothing off the end");
}

public void Test_TextAfterTheLastItemTakesItToTheNextPage() {
	int kaiser = Runner.ConnectClient("kaiser");
	ETF2LPanel panel = new ETF2LPanel("trail", Panel_OnSelect);
	panel.SetTitle("Trail");
	for (int i = 1; i <= 8; i++) {
		char id[8];
		FormatEx(id, sizeof(id), "t%d", i);
		char label[32];
		FormatEx(label, sizeof(label), "Item %d with a longer label", i);
		panel.AddItem(id, label);
	}
	for (int i = 0; i < 3; i++) {
		panel.AddText("%s", g_LongText);
	}
	panel.Show(kaiser);
	char menu[MENU_LENGTH];
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.StrContains(menu, "->7. Item 7 with a longer label\n \n->9. Next\n->0. Exit\n",
	                   "the last item went on with its text");
	Runner.SelectMenu(kaiser, 9);
	GetMenu(kaiser, menu, sizeof(menu));
	Assert.True(strlen(menu) < 512, "fits in a radio menu: %d bytes", strlen(menu));
	Assert.StrContains(menu, "->1. Item 8 with a longer label\n");
	Assert.StrContains(menu, "x\n \n->0. Previous", "SourceMod cut nothing off the end");
}

public void Test_PageLongerThanAMenuIsAnErrorAndClosesThePanels() {
	g_ErrorClient = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(g_ErrorClient, "test_gamma");
	Runner.ExpectError("Panel \"toolong\" is longer than a menu can show: 512 of 511 bytes");
	Runner.Command("test_panel_error toolong");
	AssertEvent("closed gamma reason=3");
	Assert.False(ETF2L_IsPanelOpen(g_ErrorClient), "no panel open");
}

public void Test_PanelForABotIsNotShown() {
	int bot = Runner.ConnectBot("Bot01");
	Assert.False(BuildGamma("Gamma").Show(bot));
}

public void Test_PanelIdMustNotBeTooLong() {
	Runner.ExpectError("A panel id has 1 to 31 characters");
	Runner.Command("test_panel_error panelid");
}

public void Test_ItemWithoutAnySelectCallbackIsAnError() {
	g_ErrorClient = Runner.ConnectClient("kaiser");
	Runner.ExpectError("Item \"x\" of panel \"bare\" has no select callback, and neither has the panel");
	Runner.Command("test_panel_error noselect");
}

public void Test_FixedKeyOutsideOneToEightIsAnError() {
	Runner.ExpectError("Item \"x\" is on key 9, a fixed key is 1 to 8");
	Runner.Command("test_panel_error fixedkey");
}

public void Test_ItemIdMustNotBeTooLong() {
	Runner.ExpectError("An item id has at most 31 characters, \"abcdefghijklmnopqrstuvwxyz012345\" has 32");
	Runner.Command("test_panel_error itemid");
}

public void Test_FixedKeyAfterAFreeOneIsAnError() {
	g_ErrorClient = Runner.ConnectClient("kaiser");
	Runner.ExpectError("Item \"b\" of panel \"mixed\" is on key 5, but the panel's first item is on no fixed key");
	Runner.Command("test_panel_error fixedmixed");
}

public void Test_FixedKeysOutOfOrderAreAnError() {
	g_ErrorClient = Runner.ConnectClient("kaiser");
	Runner.ExpectError("Item \"b\" of panel \"fixed\" needs a fixed key above 6");
	Runner.Command("test_panel_error fixedorder");
}

public void Test_PanelLabelRefusesAnUnknownLabel() {
	g_ErrorClient = Runner.ConnectClient("kaiser");
	Runner.ExpectError("Invalid panel label 7");
	Runner.Command("test_error panellabel");
}

public void Test_PanelLabelRefusesAClientNotConnected() {
	g_ErrorClient = MaxClients;
	Runner.ExpectError("is not connected");
	Runner.Command("test_error panellabelclient");
}

public void Test_PanelLabelsAreThePluginsPhrases() {
	int kaiser = Runner.ConnectClient("kaiser");
	char text[32];
	ETF2L_GetPanelLabel(kaiser, ETF2LPanelLabel_Previous, text, sizeof(text));
	Assert.StrEqual(text, "Previous");
	ETF2L_GetPanelLabelText(kaiser, ETF2LPanelLabel_Next, text, sizeof(text));
	Assert.StrEqual(text, "Next");
}

public void Test_PanelWithoutThePluginHasExitInEnglish() {
	UnloadPlugin("etf2l");
	int kaiser = Runner.ConnectClient("kaiser");
	Runner.ClientCommand(kaiser, "test_gamma");
	Assert.ClientMenu(kaiser, "->9. Next\n->0. Exit");
	Runner.SelectMenuItem(kaiser, "Item 2");
	AssertEvent("panel gamma item g2 by kaiser");
	LoadPlugin("etf2l");
}
