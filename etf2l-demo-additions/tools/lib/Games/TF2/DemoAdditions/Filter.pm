# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

class Games::TF2::DemoAdditions::Filter {
	use Carp qw(croak);
	use List::Util qw(any);
	use Readonly;

	# The SteamID64 of account 0 of an individual Steam account.
	Readonly my $STEAMID64_BASE => 76561197960265728;

	field $userIds  = {};
	field $accounts = {};
	field $from :param = undef;
	field $to   :param = undef;

	ADJUST :params (:$players = []) {
		my $parsed = parsePlayers($players);
		($userIds, $accounts) = $parsed->@{qw(userIds accounts)};
	}

	# User ids and SteamIDs ([U:1:42], STEAM_0:0:21, 76561197960265770) as
	# {userIds, accounts}; dies for anything else.
	sub parsePlayers ($players) {
		my (%userIds, %accounts);
		foreach my $player ($players->@*) {
			my $account = accountOf($player);
			if (defined $account) {
				$accounts{$account} = 1;
				next;
			}
			croak "'$player' is no user id and no SteamID" unless $player =~ /\A[0-9]+\z/;
			$userIds{ 0 + $player } = 1;
		}
		return {userIds => \%userIds, accounts => \%accounts};
	}

	# The account number of a SteamID in any of its forms, undef for
	# anything else.
	sub accountOf ($steamId) {
		return undef unless defined $steamId;
		return 0 + $1           if $steamId =~ /\A\[U:1:([0-9]+)\]\z/;
		return $2 * 2 + $1      if $steamId =~ /\ASTEAM_[0-5]:([01]):([0-9]+)\z/;
		return $steamId - $STEAMID64_BASE if $steamId =~ /\A[0-9]{17}\z/ && $steamId >= $STEAMID64_BASE;
		return undef;
	}

	method isEmpty () {
		return !%$userIds && !%$accounts && !defined $from && !defined $to;
	}

	# Whether an item at the tick, written by or about the players, passes.
	method keeps ($tick, @players) {
		return 0 if defined $from && $tick < $from;
		return 0 if defined $to   && $tick > $to;
		return 1 unless %$userIds || %$accounts;
		return any { $self->isListed($_) } @players;
	}

	method isListed ($player) {
		return 1 if $userIds->{ $player->user };
		my $account = accountOf($player->steamid);
		return defined $account && $accounts->{$account} ? 1 : 0;
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Filter - Which items of a demo to keep

=head1 SYNOPSIS

	my $filter = Games::TF2::DemoAdditions::Filter->new(players => ['12', '[U:1:42]'], from => 100, to => 5000);
	my @kept = grep { $filter->keeps($_->tick, $_->players) } @items;

=head1 DESCRIPTION

Keeps the items between the demo ticks C<from> and C<to> (both inclusive,
each optional) of the C<players>, given as user ids or as SteamIDs in any
form (C<[U:1:42]>, C<STEAM_0:0:21>, C<76561197960265770>). A player without
an entry in the C<userinfo> table matches only by user id. Dies for a player
that is neither.

=head1 METHODS

=head2 keeps

	my $isKept = $filter->keeps($tick, @players);

True when the tick lies in the range and one of the
L<Games::TF2::DemoAdditions::Player>s is listed (or no player is).

=head2 isEmpty

True for a filter that keeps everything.

=head2 parsePlayers

	Games::TF2::DemoAdditions::Filter::parsePlayers(['12', '[U:1:42]']);

Dies for a player that is no user id and no SteamID, as C<new> does.

=head2 accountOf

	my $account = Games::TF2::DemoAdditions::Filter::accountOf('[U:1:42]');    # 42

The account number of a SteamID in any form, undef for anything else.

=cut
