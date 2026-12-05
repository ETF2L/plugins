# Copyright 2026 ETF2L Contributors, davenonymous

package Games::TF2::DemoAdditions::Values;

use v5.36;

use Exporter qw(import);
use JSON::MaybeXS ();
use Readonly;

our @EXPORT_OK = qw(bool float32 float32s seconds);

# The digits that tell every single float apart.
Readonly my $FLOAT32_MOST_DIGITS => 9;
Readonly my $FLOAT32_LEAST_DIGITS => 6;

# A JSON boolean.
sub bool ($isTrue) {
	return $isTrue ? JSON::MaybeXS::true : JSON::MaybeXS::false;
}

# A single float as a number with the fewest digits that read back as the
# same single float: 0.021 rather than 0.0209999997913837.
sub float32 ($value) {
	foreach my $digits ($FLOAT32_LEAST_DIGITS .. $FLOAT32_MOST_DIGITS) {
		my $text = sprintf '%.*g', $digits, $value;
		return 0 + $text if unpack('f<', pack('f<', $text)) == $value;
	}
	return 0 + $value;
}

sub float32s (@values) {
	return [ map { float32($_) } @values ];
}

# Seconds from the demo's start of a demo tick, to the microsecond.
sub seconds ($tick, $tickInterval) {
	return 0 + sprintf '%.6f', $tick * $tickInterval;
}

1;

__END__

=head1 NAME

Games::TF2::DemoAdditions::Values - Numbers and booleans for the JSON output

=head1 SYNOPSIS

	use Games::TF2::DemoAdditions::Values qw(bool float32 float32s seconds);

	my $latency = float32(unpack 'f<', $bytes);

=head1 FUNCTIONS

=head2 float32, float32s

A single float (as C<unpack 'f<'> gives it) as the number with the fewest
digits that reads back as the same single float, or an array reference of
those.

=head2 bool

A JSON boolean.

=head2 seconds

	my $time = seconds($tick, $tickInterval);

The seconds of a demo tick from the demo's start, rounded to the
microsecond.

=cut
