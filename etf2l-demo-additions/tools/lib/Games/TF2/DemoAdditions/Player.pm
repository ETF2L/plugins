# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Games::TF2::DemoAdditions::Player {
	use JSON::MaybeXS ();

	field $user    :param :reader;
	field $name    :param :reader = undef;
	field $steamid :param :reader = undef;
	field $isBot   :param(bot) = undef;

	method isBot () { return $isBot }

	# A player of the demo's userinfo table, as Games::TF2::Demo gives them.
	sub fromDemo ($class, $player) {
		return $class->new(user => $player->user_id, name => $player->name, steamid => $player->steam_id, bot => $player->is_bot ? 1 : 0);
	}

	# A user id without an entry in the userinfo table.
	sub unknown ($class, $user) {
		return $class->new(user => $user);
	}

	method TO_JSON () {
		return {
			user    => $user,
			name    => $name,
			steamid => $steamid,
			bot     => defined $isBot ? ($isBot ? JSON::MaybeXS::true : JSON::MaybeXS::false) : undef,
		};
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Player - A player as a record names them

=head1 SYNOPSIS

	say $record->player->name // 'unknown', ' (', $record->player->user, ')';

=head1 DESCRIPTION

The player of a record, as the demo's C<userinfo> table had them when the
record was written: so a player who renames carries the name of that moment.

=head1 METHODS

=head2 user

The user id.

=head2 name, steamid, isBot

The name, the SteamID (such as C<[U:1:42]>, or C<BOT> for a bot) and whether
the player is a bot; all three undef for a user id without an entry in the
C<userinfo> table at that moment.

=head2 TO_JSON

C<{user, name, steamid, bot}>.

=cut
