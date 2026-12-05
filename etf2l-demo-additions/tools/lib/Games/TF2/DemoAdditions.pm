# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

package Games::TF2::DemoAdditions 0.01;

class Games::TF2::DemoAdditions {
	use Carp qw(croak);
	use Games::TF2::Demo;
	use Games::TF2::DemoAdditions::ClientCvars;
	use Games::TF2::DemoAdditions::Demo;
	use Games::TF2::DemoAdditions::Filter;
	use Games::TF2::DemoAdditions::Hitscan;
	use Games::TF2::DemoAdditions::Inputs;
	use Games::TF2::DemoAdditions::Networking;
	use Games::TF2::DemoAdditions::Record;
	use Games::TF2::DemoAdditions::ServerInfo;
	use Games::TF2::DemoAdditions::Time;
	use Games::TF2::DemoAdditions::Values qw(float32 seconds);

	field $demo          :reader;
	field $records       :reader;
	field $filter;
	field $includeAngles;

	ADJUST :params (:$file, :$players = [], :$from = undef, :$to = undef, :$include_angles = 0) {
		my $fromTime = defined $from ? Games::TF2::DemoAdditions::Time->parse($from) : undef;
		my $toTime   = defined $to   ? Games::TF2::DemoAdditions::Time->parse($to)   : undef;
		Games::TF2::DemoAdditions::Filter::parsePlayers($players);
		$includeAngles = $include_angles ? 1 : 0;

		my $parser  = Games::TF2::Demo->new(file => $file, entities => 0, temp_entities => 0, sounds => 0);
		my $handler = Games::TF2::DemoAdditions::Handler->new(demo => $parser);
		$parser->run($handler);

		my $serverInfo = $parser->server_info;
		croak "$file has no server info" unless defined $serverInfo;
		my $tickInterval = float32($serverInfo->tick_interval);
		my $header       = $parser->header;
		$demo = Games::TF2::DemoAdditions::Demo->new(
			map           => $header->map_name,
			server        => $header->server_name,
			ticks         => $header->playback_ticks,
			seconds       => float32($header->playback_time),
			tick_interval => $tickInterval,
		);
		$records = [ map { Games::TF2::DemoAdditions::Record->new($_->%*, time => seconds($_->{tick}, $tickInterval)) } $handler->changes->@* ];
		$filter  = Games::TF2::DemoAdditions::Filter->new(
			players => $players,
			from    => defined $fromTime ? $fromTime->tickAt($tickInterval) : undef,
			to      => defined $toTime   ? $toTime->tickAt($tickInterval)   : undef,
		);
	}

	method inputs () {
		return Games::TF2::DemoAdditions::Inputs->decode(records => $records, demo => $demo, filter => $filter, include_angles => $includeAngles);
	}

	method networking () {
		return Games::TF2::DemoAdditions::Networking->decode(records => $records, demo => $demo, filter => $filter);
	}

	method client_cvars () {
		return Games::TF2::DemoAdditions::ClientCvars->decode(records => $records, demo => $demo, filter => $filter);
	}

	method hitscan () {
		return Games::TF2::DemoAdditions::Hitscan->decode(records => $records, demo => $demo, filter => $filter);
	}

	# The server has no players and keeps its state from the start: no
	# filter applies.
	method server_info () {
		croak 'server_info takes no players, from or to' unless $filter->isEmpty;
		return Games::TF2::DemoAdditions::ServerInfo->decode(records => $records, demo => $demo);
	}
}

# Collects every change of the plugins' string tables, with the players of
# the userinfo table at that moment.
class Games::TF2::DemoAdditions::Handler :does(Games::TF2::Demo::Handler) {
	use Games::TF2::DemoAdditions::Player;
	use Readonly;

	Readonly my $OWN_TABLE      => qr{\A(?:inputs|networking|client-cvars|hitscan|server-info)/};
	Readonly my $USERINFO_TABLE => 'userinfo';

	field $demo :param;
	field $changes :reader = [];
	field $players = {};
	field $isPlayersStale = 1;

	method on_string_table_changed ($change) {
		my $tableName = $change->table;
		if ($tableName eq $USERINFO_TABLE) {
			$isPlayersStale = 1;
			return;
		}
		return unless $tableName =~ $OWN_TABLE;

		$self->refreshPlayers if $isPlayersStale;
		my $table = $demo->string_table($tableName);
		push $changes->@*,
		  {
			tick    => $change->demo_tick,
			table   => $tableName,
			key     => $table->text($change->index),
			data    => $table->user_data($change->index) // '',
			players => $players,
		  };
		return;
	}

	# A new snapshot, so that the records written before keep theirs.
	method refreshPlayers () {
		$players        = { map { $_->user_id => Games::TF2::DemoAdditions::Player->fromDemo($_) } $demo->players };
		$isPlayersStale = 0;
		return;
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions - Read what the etf2l-demo-additions plugins wrote into a SourceTV demo

=head1 SYNOPSIS

	use Games::TF2::DemoAdditions;

	my $reader = Games::TF2::DemoAdditions->new(file => 'match.dem');
	foreach my $sample ($reader->networking->samples->@*) {
		say $sample->tick, ' ', $sample->player->name // '?', ' ', $sample->latency->{out};
	}

	# Only one player's hits, from 1:30 to 2:00
	my $hitscan = Games::TF2::DemoAdditions->new(file => 'match.dem', players => ['[U:1:42]'], from => '1:30', to => '2:00')->hitscan;

	# Everything as JSON
	print JSON::MaybeXS->new(convert_blessed => 1, canonical => 1, pretty => 1)->encode($reader->inputs);

=head1 DESCRIPTION

The five etf2l-demo-additions plugins write through the C<demoadddata>
extension into string tables of their own in the SourceTV demo being
recorded. This class reads a demo once with L<Games::TF2::Demo> and keeps
every change of those tables as a L<Games::TF2::DemoAdditions::Record>, with
the players of the demo's C<userinfo> table at that moment; its methods
decode the records of one plugin each. Each result has a C<TO_JSON>, which
the command L<tf2-demo-additions> prints.

=head1 CONSTRUCTOR

	my $reader = Games::TF2::DemoAdditions->new(
		file           => 'match.dem',
		players        => [ '12', '[U:1:42]' ],    # optional
		from           => '1m30s',                 # optional
		to             => 9000,                    # optional
		include_angles => 1,                       # optional
	);

=over

=item file

The SourceTV demo.

=item players

Keep only the items of these players: user ids or SteamIDs in any form
(C<[U:1:42]>, C<STEAM_0:0:21>, C<76561197960265770>). A hit is kept for its
shooter or its victim.

=item from, to

Keep only the items from and to these points, both inclusive: a demo tick
(C<4711>) or a time from the demo's start (C<90s>, C<90.5s>, C<1m30s>,
C<1h2m>, C<1:30>, C<1:02:30>), rounded down to its tick.

=item include_angles

For C<inputs>: keep every record of C<sm_etf2l_demoadd_inputs_angles 1>
with its angles. Without it such records are reduced to the changes, as a
demo recorded without the angles has them.

=back

Dies with a L<Games::TF2::Demo::Error> for a demo that cannot be read, and
for a player, C<from> or C<to> that is none of the forms above.

=head1 METHODS

=head2 inputs, networking, client_cvars, hitscan, server_info

The records of a plugin, decoded and filtered:
L<Games::TF2::DemoAdditions::Inputs>, L<Games::TF2::DemoAdditions::Networking>,
L<Games::TF2::DemoAdditions::ClientCvars>,
L<Games::TF2::DemoAdditions::Hitscan>,
L<Games::TF2::DemoAdditions::ServerInfo>. C<server_info> dies when the
reader has players, C<from> or C<to>: the server has no players and keeps
its state from the start of the demo.

=head2 demo

The L<Games::TF2::DemoAdditions::Demo>: map, server, length and tick
interval.

=head2 records

Every L<Games::TF2::DemoAdditions::Record> of the plugins' tables, in the
order of the demo, unfiltered.

=head1 SEE ALSO

L<tf2-demo-additions>, L<Games::TF2::Demo>, the plugins' documents in
F<etf2l-demo-additions/docs/> of the ETF2L plugins' repository.

=head1 AUTHOR

ETF2L Contributors, davenonymous

=head1 COPYRIGHT AND LICENSE

Copyright 2026 ETF2L Contributors, davenonymous

This library is free software; you can redistribute it and/or modify it
under the same terms as Perl itself.

=cut
