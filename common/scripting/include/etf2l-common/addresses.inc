/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Addresses of the engine's and the game's variables from a gamedata file.
 * SourceMod's "Addresses" reach a variable by its symbol on Linux and by the
 * address an instruction holds on 32-bit Windows. 64-bit Windows code holds
 * a displacement from the end of the instruction instead, which SourceMod
 * cannot follow: there the gamedata names where the displacement is, under
 * the variable's name with "::displacement" appended, and the displacement
 * must be the last field of its instruction.
 */

#if defined _etf2l_common_addresses_included
#endinput
#endif
#define _etf2l_common_addresses_included

#define ADDRESSES_NAME_LENGTH 128
// The size of an instruction's displacement, which ends the instruction.
#define ADDRESSES_DISPLACEMENT_SIZE 4

/**
 * The address of a variable the gamedata names: its entry <name>, or the
 * displacement at <name>::displacement followed to the variable.
 *
 * @return           The variable's address, or Address_Null when neither
 *                   entry resolves on this platform.
 */
stock Address Addresses_Get(GameData gamedata, const char[] name) {
	Address address = gamedata.GetAddress(name);
	if (address != Address_Null) {
		return address;
	}
	char displacementName[ADDRESSES_NAME_LENGTH];
	FormatEx(displacementName, sizeof(displacementName), "%s::displacement", name);
	Address displacement = gamedata.GetAddress(displacementName);
	if (displacement == Address_Null) {
		return Address_Null;
	}
	int distance = LoadFromAddress(displacement, NumberType_Int32);
	return displacement + view_as<Address>(ADDRESSES_DISPLACEMENT_SIZE + distance);
}
