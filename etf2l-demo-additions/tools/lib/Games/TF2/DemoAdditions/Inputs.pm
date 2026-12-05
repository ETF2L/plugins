# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

use Games::TF2::DemoAdditions::Item;

class Games::TF2::DemoAdditions::Inputs {
	use Games::TF2::DemoAdditions::Values qw(seconds);
	use Readonly;

	Readonly my $INPUTS_TABLE   => 'inputs/inputs';
	Readonly my $COMMANDS_TABLE => 'inputs/commands';
	Readonly my $TIMING_TABLE   => 'inputs/timing';
	Readonly my @TABLES         => ($INPUTS_TABLE, $COMMANDS_TABLE, $TIMING_TABLE);

	Readonly my $INPUT_VERSION   => 1;
	Readonly my $INPUT_FLAG_FULL => 1 << 0;
	Readonly my $CHANGES_BYTES   => 21;
	Readonly my $FULL_BYTES      => 45;

	# The buttons, weapon switch, impulse and movement of an input record,
	# which tell whether it changed anything.
	Readonly my $CHANGE_OFFSET => 2;
	Readonly my $CHANGE_BYTES  => 19;

	Readonly my $TIMING_VERSION               => 1;
	Readonly my $TIMING_FLAG_NULL_COMMAND     => 1 << 0;
	Readonly my $TIMING_FLAG_REPLAYED_COMMAND => 1 << 1;
	Readonly my $TIMING_BYTES                 => 9;

	Readonly my $COMMANDS_VERSION => '1';
	Readonly my $VERSION_KEY      => '.version';

	# The game's button bits (in_buttons.h), lowest bit first.
	Readonly my @BUTTON_NAMES => qw(
	  attack jump duck forward back use cancel left right moveleft moveright attack2 run reload alt1 alt2
	  score speed walk zoom weapon1 weapon2 bullrush grenade1 grenade2 attack3
	);

	field $demo     :param :reader;
	field $inputs   :param :reader;
	field $left     :param :reader;
	field $commands :param :reader;
	field $timing   :param :reader;
	field $unknownRecords :param(unknown_records) :reader;

	sub decode ($class, %args) {
		my ($records, $filter) = @args{qw(records filter)};
		my $includeAngles = $args{include_angles} ? 1 : 0;
		my $areCommandsKnown = grep { $_->table eq $COMMANDS_TABLE && $_->key eq $VERSION_KEY && $_->data eq $COMMANDS_VERSION } $records->@*;
		my %unknown = map { $_ => 0 } @TABLES;
		my %found   = (inputs => [], left => [], commands => [], timing => []);

		# The change part of every player's last input record, for the
		# reduction of full records.
		my %lastChange;
		foreach my $record ($records->@*) {
			my $table = $record->table;
			next unless exists $unknown{$table};
			next if $record->key eq $VERSION_KEY;
			my $user = $record->user;
			if (!defined $user) {
				++$unknown{$table};
				next;
			}

			if ($table eq $INPUTS_TABLE && $record->isEmpty) {
				delete $lastChange{$user};
				push $found{left}->@*, Games::TF2::DemoAdditions::Inputs::Left->new(tick => $record->tick, time => $record->time, player => $record->player);
				next;
			}
			if ($table eq $INPUTS_TABLE) {
				my $input = inputOf($record, $includeAngles);
				if (!defined $input) {
					++$unknown{$table};
					next;
				}
				my $change = substr $record->data, $CHANGE_OFFSET, $CHANGE_BYTES;
				my $isRepeat = !$includeAngles && $input->isFull && defined $lastChange{$user} && $lastChange{$user} eq $change;
				$lastChange{$user} = $change;
				push $found{inputs}->@*, $input unless $isRepeat;
				next;
			}

			my $item = $table eq $COMMANDS_TABLE ? ($areCommandsKnown ? commandOf($record) : undef) : timingOf($record, $args{demo}->tickInterval);
			if (!defined $item) {
				++$unknown{$table};
				next;
			}
			push $found{ $table eq $COMMANDS_TABLE ? 'commands' : 'timing' }->@*, $item;
		}

		my %kept;
		foreach my $kind (keys %found) {
			$kept{$kind} = [ grep { $filter->keeps($_->tick, $_->players) } $found{$kind}->@* ];
		}
		return $class->new(%kept, demo => $args{demo}, unknown_records => \%unknown);
	}

	# An input, or undef for a record of another version or size. Without
	# the angles a full record loses them.
	sub inputOf ($record, $includeAngles) {
		my $data = $record->data;
		return undef if length $data < 2;
		my ($version, $flags) = unpack 'C C', $data;
		return undef unless $version == $INPUT_VERSION;
		my $isFull = $flags & $INPUT_FLAG_FULL ? 1 : 0;
		return undef unless length $data == ($isFull ? $FULL_BYTES : $CHANGES_BYTES);

		my ($mask, $impulse, $weapon, @move) = unpack 'x2 V C v f<3', $data;
		my %angles;
		if ($isFull && $includeAngles) {
			my ($pitch, $yaw, $roll, $mouseX, $mouseY, $commandNumber, $tickCount) = unpack 'x21 f<3 s<2 V V', $data;
			%angles = (angles => [ $pitch, $yaw, $roll ], mouse => [ $mouseX, $mouseY ], command_number => $commandNumber, tick_count => $tickCount);
		}
		return Games::TF2::DemoAdditions::Inputs::Input->new(
			tick    => $record->tick,
			time    => $record->time,
			player  => $record->player,
			buttons => [ buttonNames($mask) ],
			mask    => $mask,
			weapon  => $weapon,
			impulse => $impulse,
			move    => \@move,
			full    => $isFull,
			%angles,
		);
	}

	sub commandOf ($record) {
		my @fields = $record->fields;
		return undef unless @fields == 2;
		return Games::TF2::DemoAdditions::Inputs::Command->new(
			tick      => $record->tick,
			time      => $record->time,
			player    => $record->player,
			command   => $fields[0],
			arguments => $fields[1],
		);
	}

	# The record's frame is the tick after the one it describes.
	sub timingOf ($record, $tickInterval) {
		my $data = $record->data;
		return undef unless length $data == $TIMING_BYTES;
		my ($version, $flags, $commands, $lastCommand, $skipped) = unpack 'C C C V v', $data;
		return undef unless $version == $TIMING_VERSION;
		my $tick = $record->tick > 0 ? $record->tick - 1 : 0;
		return Games::TF2::DemoAdditions::Inputs::Timing->new(
			tick             => $tick,
			time             => seconds($tick, $tickInterval),
			player           => $record->player,
			commands         => $commands,
			last_command     => $lastCommand,
			skipped          => $skipped,
			null_command     => $flags & $TIMING_FLAG_NULL_COMMAND     ? 1 : 0,
			replayed_command => $flags & $TIMING_FLAG_REPLAYED_COMMAND ? 1 : 0,
		);
	}

	# The held buttons by name; a bit without a name is "bit<n>".
	sub buttonNames ($mask) {
		return map { $BUTTON_NAMES[$_] // "bit$_" } grep { $mask & (1 << $_) } 0 .. 31;
	}

	method TO_JSON () {
		return {demo => $demo, inputs => $inputs, left => $left, commands => $commands, timing => $timing, unknown_records => $unknownRecords};
	}
}

class Games::TF2::DemoAdditions::Inputs::Input :does(Games::TF2::DemoAdditions::Item) {
	use Games::TF2::DemoAdditions::Values qw(float32s);

	field $buttons :param :reader;
	field $mask    :param :reader;
	field $weapon  :param :reader;
	field $impulse :param :reader;
	field $move    :param :reader;
	field $isFull  :param(full) = 0;
	field $angles        :param :reader = undef;
	field $mouse         :param :reader = undef;
	field $commandNumber :param(command_number) :reader = undef;
	field $tickCount     :param(tick_count)     :reader = undef;

	# Whether the record is one of every user command, with the angles.
	method isFull () { return $isFull }

	method TO_JSON () {
		my %angles = defined $angles ? (angles => float32s($angles->@*), mouse => $mouse, command_number => $commandNumber, tick_count => $tickCount) : ();
		return {$self->itemJson, buttons => $buttons, mask => $mask, weapon => $weapon, impulse => $impulse, move => float32s($move->@*), %angles};
	}
}

class Games::TF2::DemoAdditions::Inputs::Left :does(Games::TF2::DemoAdditions::Item) {
	method TO_JSON () { return {$self->itemJson} }
}

class Games::TF2::DemoAdditions::Inputs::Command :does(Games::TF2::DemoAdditions::Item) {
	field $command   :param :reader;
	field $arguments :param :reader;

	method TO_JSON () { return {$self->itemJson, command => $command, arguments => $arguments} }
}

class Games::TF2::DemoAdditions::Inputs::Timing :does(Games::TF2::DemoAdditions::Item) {
	use Games::TF2::DemoAdditions::Values qw(bool);

	field $commands        :param :reader;
	field $lastCommand     :param(last_command) :reader;
	field $skipped         :param :reader;
	field $nullCommand     :param(null_command);
	field $replayedCommand :param(replayed_command);

	method isNullCommand ()     { return $nullCommand }
	method isReplayedCommand () { return $replayedCommand }

	method TO_JSON () {
		return {
			$self->itemJson,
			commands         => $commands,
			last_command     => $lastCommand,
			skipped          => $skipped,
			null_command     => bool($nullCommand),
			replayed_command => bool($replayedCommand),
		};
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Inputs - What etf2l-demo-additions-inputs wrote into a demo

=head1 SYNOPSIS

	my $inputs = Games::TF2::DemoAdditions->new(file => 'match.dem')->inputs;
	foreach my $input ($inputs->inputs->@*) {
		say $input->tick, ' ', $input->player->name // '?', ' ', join '+', $input->buttons->@*;
	}

=head1 DESCRIPTION

The players' user commands from the table C<inputs/inputs>, their console
commands from C<inputs/commands> and the timing of their user commands from
C<inputs/timing>, made by L<Games::TF2::DemoAdditions/inputs>.

=head1 METHODS

=head2 inputs

Every input record kept, in the order of the demo, each a
C<Games::TF2::DemoAdditions::Inputs::Input> with C<tick>, C<time>,
C<player>, C<buttons> (the held buttons by name; a bit without one is
C<bit>I<n>), C<mask>, C<weapon> (the entity index of the weapon the command
switches to, or 0), C<impulse> and C<move> (forward, side and up). Without
C<sm_etf2l_demoadd_inputs_angles> the plugin writes a record when one of
these changed. With it the plugin writes every user command: with the
reader's C<include_angles> each carries C<angles> (pitch, yaw, roll),
C<mouse>, C<command_number> and C<tick_count> as well, and C<isFull> is true;
without it only those that changed anything are kept, and without these
four.

=head2 left

Every player who left, in the order of the demo: they have no input from
there on. Each has C<tick>, C<time> and C<player>.

=head2 commands

Every recorded console command, each with C<tick>, C<time>, C<player>,
C<command> (in lower case) and C<arguments>.

=head2 timing

Every tick in which the server ran no user command or more than one for a
player, skipped command numbers, or ran a command of its own. Each has the
C<tick> the record describes (the one before its frame's), C<time>,
C<player>, C<commands> (the player's own commands the server ran in that
tick), C<lastCommand>, C<skipped> (command numbers the server never ran),
C<isNullCommand> (the server had no command of the player and ran a null
one) and C<isReplayedCommand> (it ran the last one again).

=head2 unknownRecords

The records of each of the three tables that could not be read, by table:
of a format version this module does not know, of the wrong size or without
a user id.

=head2 demo

The L<Games::TF2::DemoAdditions::Demo>.

=head2 TO_JSON

C<{demo, inputs, left, commands, timing, unknown_records}>.

=cut
