/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The four actions of sm_etf2l_connect, of the subcommand "connect" of
 * sm_etf2l and of the Connect menu: address (the connect commands), sdr (the
 * offer), stv (the SourceTV connect commands) and info. Each has here its
 * name, description and menu phrase, one check that tells why a client may
 * not use it now, and what it runs. The getopt specs, the commands and the
 * Connect menu all read this table, so the menu hides exactly the actions
 * the commands would refuse, and run them through Actions_Perform, which
 * tells a refused caller why.
 */

#if defined _etf2l_connect_actions_included
#endinput
#endif
#define _etf2l_connect_actions_included

#define ADMIN_OVERRIDE "sm_etf2l_connect_admin"

// In the order of the Connect menu.
enum ConnectAction {
	ConnectAction_Address = 0,
	ConnectAction_Sdr,
	ConnectAction_Stv,
	ConnectAction_Info
};

static const char ACTION_NAMES[ConnectAction][] = {"address", "sdr", "stv", "info"};
static const char ACTION_DESCRIPTIONS[ConnectAction][] = {
	"The connect commands, direct and through SDR, as !connect",
	"Offers to reconnect through SDR, as !sdr_me",
	"The SourceTV connect commands through SDR and direct, as !stv",
	"Steam logon and VAC, whether the server runs SDR, its addresses, blocking, the SDR lines and the SDR clients (generic flag); the default in the console"
};
static const char ACTION_MENU_PHRASES[ConnectAction][] = {"Menu Address", "Menu Reconnect", "Menu Stv", "Menu Info"};
// Whether the Connect menu shows again after the action; the offer's connect
// dialog takes over instead.
static const bool ACTION_RESHOWS_MENU[ConnectAction] = {true, false, true, true};
// The order of the commands in the help of the getopt specs.
static const ConnectAction HELP_ORDER[] = {ConnectAction_Info, ConnectAction_Address, ConnectAction_Sdr,
                                           ConnectAction_Stv};

// Why a client may not use an action now.
enum ActionRefusal {
	ActionRefusal_None = 0,
	ActionRefusal_InGameOnly,
	ActionRefusal_OfferDisabled,
	ActionRefusal_AlreadySdr,
	ActionRefusal_NotSdr,
	ActionRefusal_StvDisabled,
	ActionRefusal_StvOff,
	ActionRefusal_NoAccessInfo
};

static const char REFUSAL_PHRASES[ActionRefusal][] = {
	"", "In Game Only", "Offer Disabled", "Already Sdr", "Not Sdr", "Stv Disabled", "Stv Off", "No Access Info"
};
// Whether a refusal is told in chat and console like the actions' own
// lines rather than replied to the command.
static const bool REFUSAL_IS_TOLD[ActionRefusal] = {false, false, false, false, false, false, true, false};

/**
 * Adds the actions as commands of a getopt spec.
 */
void Actions_DeclareCommands(GetoptSpec spec) {
	for (int i = 0; i < sizeof(HELP_ORDER); i++) {
		ConnectAction action = HELP_ORDER[i];
		spec.Command(ACTION_NAMES[action]).Description(ACTION_DESCRIPTIONS[action]);
	}
}

/**
 * The number of actions.
 */
int Actions_Count() {
	return sizeof(ACTION_NAMES);
}

/**
 * The action of a command or menu item name; false for none.
 */
bool Actions_FromName(const char[] name, ConnectAction &action) {
	for (int i = 0; i < sizeof(ACTION_NAMES); i++) {
		if (StrEqual(name, ACTION_NAMES[i])) {
			action = view_as<ConnectAction>(i);
			return true;
		}
	}
	return false;
}

/**
 * The name of an action, as its command and menu item take it.
 */
void Actions_GetName(ConnectAction action, char[] buffer, int maxlength) {
	strcopy(buffer, maxlength, ACTION_NAMES[action]);
}

/**
 * The phrase of an action's item in the Connect menu.
 */
void Actions_GetMenuPhrase(ConnectAction action, char[] buffer, int maxlength) {
	strcopy(buffer, maxlength, ACTION_MENU_PHRASES[action]);
}

/**
 * Whether the Connect menu shows again after the action's item.
 */
bool Actions_ReshowsMenu(ConnectAction action) {
	return ACTION_RESHOWS_MENU[action];
}

/**
 * Why the client (0 for the server console) may not use the action now, or
 * ActionRefusal_None.
 */
ActionRefusal Actions_Check(int client, ConnectAction action) {
	switch (action) {
		case ConnectAction_Sdr: {
			return CheckOffer(client);
		}
		case ConnectAction_Stv: {
			return CheckSourceTv();
		}
		case ConnectAction_Info: {
			return MayReadInfo(client) ? ActionRefusal_None : ActionRefusal_NoAccessInfo;
		}
	}
	return ActionRefusal_None;
}

/**
 * Runs an action for its caller (0 for the server console), or tells the
 * caller why it may not use it now.
 */
void Actions_Perform(int client, ConnectAction action) {
	ActionRefusal refusal = Actions_Check(client, action);
	if (refusal == ActionRefusal_None) {
		Run(client, action);
		return;
	}
	if (REFUSAL_IS_TOLD[refusal]) {
		Output_Tell(client, "{warning}", REFUSAL_PHRASES[refusal]);
		return;
	}
	Output_Reply(client, REFUSAL_PHRASES[refusal]);
}

static void Run(int client, ConnectAction action) {
	switch (action) {
		case ConnectAction_Address: {
			Tell_Address(client);
		}
		case ConnectAction_Sdr: {
			Offer_ToCaller(client);
		}
		case ConnectAction_Stv: {
			Tell_SourceTv(client);
		}
		case ConnectAction_Info: {
			Tell_Info(client);
		}
	}
}

// The offer is for a directly connected player on an SDR server while
// sm_etf2l_connect_sdr_offer allows it.
static ActionRefusal CheckOffer(int client) {
	if (client == 0) {
		return ActionRefusal_InGameOnly;
	}
	if (!g_CvarOffer.BoolValue) {
		return ActionRefusal_OfferDisabled;
	}
	if (Clients_IsSdr(client)) {
		return ActionRefusal_AlreadySdr;
	}
	return Address_ServerIsSdr() ? ActionRefusal_None : ActionRefusal_NotSdr;
}

// The SourceTV commands while sm_etf2l_connect_stv allows them and SourceTV
// is on (tv_enable).
static ActionRefusal CheckSourceTv() {
	if (!g_CvarStv.BoolValue) {
		return ActionRefusal_StvDisabled;
	}
	return FindConVar("tv_enable").BoolValue ? ActionRefusal_None : ActionRefusal_StvOff;
}

// The server console, admins with the generic flag or the override
// sm_etf2l_connect_admin.
static bool MayReadInfo(int client) {
	return client == 0 || CheckCommandAccess(client, ADMIN_OVERRIDE, ADMFLAG_GENERIC, true);
}
