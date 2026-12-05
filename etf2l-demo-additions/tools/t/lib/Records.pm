# Copyright 2026 ETF2L Contributors, davenonymous
#
# Records and players built in the tests, without a demo.

package Records;

use v5.36;

use Exporter qw(import);
use Games::TF2::DemoAdditions::Demo;
use Games::TF2::DemoAdditions::Filter;
use Games::TF2::DemoAdditions::Player;
use Games::TF2::DemoAdditions::Record;
use Readonly;

our @EXPORT_OK = qw(record decodeWith player $TICK_INTERVAL);

Readonly our $TICK_INTERVAL => 0.015;

my %players = (
	12 => Games::TF2::DemoAdditions::Player->new(user => 12, name => 'dave',  steamid => '[U:1:42]', bot => 0),
	15 => Games::TF2::DemoAdditions::Player->new(user => 15, name => 'enemy', steamid => '[U:1:77]', bot => 0),
	3  => Games::TF2::DemoAdditions::Player->new(user => 3,  name => 'Bot',   steamid => 'BOT',      bot => 1),
);

sub player ($user) { return $players{$user} }

sub record (%args) {
	return Games::TF2::DemoAdditions::Record->new(
		tick    => $args{tick} // 7,
		time    => ($args{tick} // 7) * $TICK_INTERVAL,
		table   => $args{table},
		key     => $args{key} // '12',
		data    => $args{data} // '',
		players => \%players,
	);
}

# The result of a decoder's decode on the records, with the filter's
# arguments and those of the decoder.
sub decodeWith ($class, $records, %args) {
	my %filter = map { $_ => delete $args{$_} } grep { exists $args{$_} } qw(players from to);
	my $demo   = Games::TF2::DemoAdditions::Demo->new(map => 'cp_test', server => 'test', ticks => 1000, seconds => 15, tick_interval => $TICK_INTERVAL);
	return $class->decode(records => $records, demo => $demo, filter => Games::TF2::DemoAdditions::Filter->new(%filter), %args);
}

1;
