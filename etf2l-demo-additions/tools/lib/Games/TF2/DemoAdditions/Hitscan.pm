# Copyright 2026 ETF2L Contributors, davenonymous

use v5.36;
use Object::Pad 0.800;

use Games::TF2::DemoAdditions::Item;

class Games::TF2::DemoAdditions::Hitscan {
	use Readonly;
	use Scalar::Util qw(refaddr);

	Readonly my $SHOTS_TABLE        => 'hitscan/shots';
	Readonly my $HITS_TABLE         => 'hitscan/hits';
	Readonly my $SHOT_VERSION       => 1;
	Readonly my $SHOT_BYTES         => 57;
	Readonly my $SHOT_FLAG_CRITICAL => 1 << 0;
	Readonly my $HIT_VERSION        => 1;
	Readonly my $HIT_BYTES          => 20;

	# The game's damage bit of a critical hit (DMG_CRITICAL, the engine's
	# DMG_ACID).
	Readonly my $DAMAGE_CRITICAL => 1 << 20;
	Readonly my @HIT_KINDS       => qw(bullet melee sentry explosion flame projectile other);
	Readonly my @HITGROUP_NAMES  => qw(generic head chest stomach leftarm rightarm leftleg rightleg);

	field $demo  :param :reader;
	field $shots :param :reader;
	field $hits  :param :reader;
	field $unknownRecords :param(unknown_records) :reader;

	sub decode ($class, %args) {
		my ($records, $filter) = @args{qw(records filter)};
		my %unknown = ($SHOTS_TABLE => 0, $HITS_TABLE => 0);
		my (@shots, @hits, %lastShotOf);
		foreach my $record (grep { exists $unknown{ $_->table } } $records->@*) {
			if ($record->table eq $SHOTS_TABLE) {
				my $shot = shotOf($record);
				if (!defined $shot) {
					++$unknown{$SHOTS_TABLE};
					next;
				}
				$lastShotOf{ $record->user . '/' . $shot->commandNumber } = $shot;
				push @shots, $shot;
				next;
			}

			my $hit = hitOf($record);
			if (!defined $hit) {
				++$unknown{$HITS_TABLE};
				next;
			}
			$hit->pairWith($lastShotOf{ $record->user . '/' . $hit->commandNumber }) if $hit->kind eq 'bullet';
			push @hits, $hit;
		}

		my @keptShots = grep { $filter->keeps($_->tick, $_->players) } @shots;
		my @keptHits  = grep { $filter->keeps($_->tick, $_->players) } @hits;
		my %indexOf   = map { refaddr($keptShots[$_]) => $_ } 0 .. $#keptShots;
		$_->setShotIndex($indexOf{ refaddr($_->shot) }) foreach grep { $_->kind eq 'bullet' && defined $_->shot } @keptHits;
		return $class->new(demo => $args{demo}, shots => \@keptShots, hits => \@keptHits, unknown_records => \%unknown);
	}

	# A shot, or undef for a record of another version or size or without a
	# user id.
	sub shotOf ($record) {
		my $data = $record->data;
		return undef unless defined $record->user && length $data == $SHOT_BYTES;
		my ($version, $flags, $weaponId, $mode, $seed, $spread, @values) = unpack 'C C v C V f< f<3 f<2 V V V f< f< f<', $data;
		return undef unless $version == $SHOT_VERSION;
		my ($commandNumber, $commandTick, $serverTick, $avgLatency, $latency, $lerp) = @values[ 5 .. 10 ];
		return Games::TF2::DemoAdditions::Hitscan::Shot->new(
			tick           => $record->tick,
			time           => $record->time,
			player         => $record->player,
			weapon_id      => $weaponId,
			mode           => $mode,
			seed           => $seed,
			spread         => $spread,
			critical       => $flags & $SHOT_FLAG_CRITICAL ? 1 : 0,
			origin         => [ @values[ 0 .. 2 ] ],
			angles         => [ @values[ 3 .. 4 ] ],
			command_number => $commandNumber,
			command_tick   => $commandTick,
			server_tick    => $serverTick,
			avg_latency    => $avgLatency,
			latency        => $latency,
			lerp           => $lerp,
		);
	}

	# A hit, or undef for a record of another version, size or kind or
	# without a user id.
	sub hitOf ($record) {
		my $data = $record->data;
		return undef unless defined $record->user && length $data == $HIT_BYTES;
		my ($version, $kind, $victim, $hitbox, $hitgroup, $damage, $damageType, $commandNumber) = unpack 'C C V C C f< V V', $data;
		return undef unless $version == $HIT_VERSION && defined $HIT_KINDS[$kind];
		return Games::TF2::DemoAdditions::Hitscan::Hit->new(
			tick           => $record->tick,
			time           => $record->time,
			player         => $record->player,
			victim         => $record->playerOf($victim),
			kind           => $HIT_KINDS[$kind],
			hitbox         => $hitbox,
			hitgroup       => $hitgroup,
			hitgroup_name  => $HITGROUP_NAMES[$hitgroup] // "group$hitgroup",
			damage         => $damage,
			damage_type    => $damageType,
			critical       => $damageType & $DAMAGE_CRITICAL ? 1 : 0,
			command_number => $commandNumber,
		);
	}

	method TO_JSON () {
		return {demo => $demo, shots => $shots, hits => $hits, unknown_records => $unknownRecords};
	}
}

class Games::TF2::DemoAdditions::Hitscan::Shot :does(Games::TF2::DemoAdditions::Item) {
	use Games::TF2::DemoAdditions::Values qw(bool float32 float32s);

	field $weaponId      :param(weapon_id) :reader;
	field $mode          :param :reader;
	field $seed          :param :reader;
	field $spread        :param :reader;
	field $isCritical    :param(critical);
	field $origin        :param :reader;
	field $angles        :param :reader;
	field $commandNumber :param(command_number) :reader;
	field $commandTick   :param(command_tick) :reader;
	field $serverTick    :param(server_tick) :reader;
	field $avgLatency    :param(avg_latency) :reader;
	field $latency       :param :reader;
	field $lerp          :param :reader;

	method isCritical () { return $isCritical }

	method TO_JSON () {
		return {
			$self->itemJson,
			weapon_id      => $weaponId,
			mode           => $mode,
			seed           => $seed,
			spread         => float32($spread),
			critical       => bool($isCritical),
			origin         => float32s($origin->@*),
			angles         => float32s($angles->@*),
			command_number => $commandNumber,
			command_tick   => $commandTick,
			server_tick    => $serverTick,
			avg_latency    => float32($avgLatency),
			latency        => float32($latency),
			lerp           => float32($lerp),
		};
	}
}

class Games::TF2::DemoAdditions::Hitscan::Hit :does(Games::TF2::DemoAdditions::Item) {
	use Games::TF2::DemoAdditions::Values qw(bool float32);

	field $victim        :param :reader;
	field $kind          :param :reader;
	field $hitbox        :param :reader;
	field $hitgroup      :param :reader;
	field $hitgroupName  :param(hitgroup_name) :reader;
	field $damage        :param :reader;
	field $damageType    :param(damage_type) :reader;
	field $isCritical    :param(critical);
	field $commandNumber :param(command_number) :reader;
	field $shot          :reader = undef;
	field $shotIndex     :reader = undef;

	method isCritical () { return $isCritical }

	# The shot a bullet came from: the last of the shooter with the same
	# command number before it.
	method pairWith ($pairedShot) {
		$shot = $pairedShot;
		return $self;
	}

	# The shot's index among the shots kept with the hit.
	method setShotIndex ($index) {
		$shotIndex = $index;
		return $self;
	}

	method TO_JSON () {
		my %shotJson = $kind eq 'bullet' ? (shot => $shotIndex) : ();
		return {
			$self->itemJson,
			victim         => $victim,
			kind           => $kind,
			hitbox         => $hitbox,
			hitgroup       => $hitgroup,
			hitgroup_name  => $hitgroupName,
			damage         => float32($damage),
			damage_type    => $damageType,
			critical       => bool($isCritical),
			command_number => $commandNumber,
			%shotJson,
		};
	}
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Hitscan - What etf2l-demo-additions-hitscan wrote into a demo

=head1 SYNOPSIS

	my $hitscan = Games::TF2::DemoAdditions->new(file => 'match.dem')->hitscan;
	foreach my $hit (grep { $_->kind eq 'bullet' } $hitscan->hits->@*) {
		say $hit->player->name // '?', ' hit ', $hit->victim->name // '?', ' in the ', $hit->hitgroupName;
	}

=head1 DESCRIPTION

The hitscan shots from the table C<hitscan/shots> and the trace attacks on
players from C<hitscan/hits>, made by L<Games::TF2::DemoAdditions/hitscan>.
A bullet's hit is paired with its shot by the shooter and the command
number, in the order of the demo.

=head1 METHODS

=head2 shots

Every shot kept, in the order of the demo: one call of the game's bullet
firing code with all its bullets. Each has C<tick>, C<time>, C<player> (the
shooter), C<weaponId> (the game's C<TF_WEAPON_...>), C<mode> (0 for the
primary, 1 for the secondary fire mode), C<seed> and C<spread> of the
bullets, C<isCritical>, C<origin>, C<angles> (pitch and yaw, as exact as the
server had them), C<commandNumber> (the user command the shot came from),
C<commandTick> (the tick count the client sent with it), C<serverTick> (the
server's tick when it ran it), C<avgLatency> and C<latency> (the shooter's
outgoing latency in seconds, averaged and the one lag compensation takes; 0
for a bot) and C<lerp> (the interpolation time in seconds).

=head2 hits

Every hit kept, in the order of the demo: a trace attack on a player, by a
bullet, a melee swing, or the explosion, flame or projectile that the game
also hands to trace attacks. Each has C<tick>, C<time>, C<player> (the
shooter), C<victim> (a L<Games::TF2::DemoAdditions::Player> as well),
C<kind> (C<bullet>, C<melee>, C<sentry>, C<explosion>, C<flame>,
C<projectile> or C<other>), C<hitbox>, C<hitgroup> and C<hitgroupName>
(C<group>I<n> for a number without one), C<damage> (before resistances; an
explosion's after its falloff), C<damageType> (the game's damage bits),
C<isCritical> and C<commandNumber> (0 for a hit outside a user command,
such as a projectile's or a sentry gun's). A bullet's C<shot> is its paired
shot, and C<shotIndex> that shot's index in C<shots>: undef when the shot
was not found or not kept.

=head2 unknownRecords

The records of each table that could not be read, by table: of a format
version this module does not know, of the wrong size or kind, or without a
user id.

=head2 demo

The L<Games::TF2::DemoAdditions::Demo>.

=head2 TO_JSON

C<{demo, shots, hits, unknown_records}>; a bullet's hit has C<shot>, its
C<shotIndex>.

=cut
