#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of etf2l-demo-additions-client-cvars against a running
# server with all five plugins, such as tf2-mini-server. A headless player
# answers the server's cvar queries as the test tells it while SourceTV
# records; the test reads client-cvars/answers back from the demos. See the
# POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib", "$RealBin/../tools/lib";

use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;

use DemoAdditions::Test::Server;

Readonly my $LISTED        => 25;
Readonly my $TIMEOUT       => 1;
Readonly my $FAST_INTERVAL => 0.5;
Readonly my $SLOW_INTERVAL => 600;
Readonly my $ANSWER_WAIT   => 4;
Readonly my $OTHER_MAP     => 'koth_product_final';
Readonly my %ANSWERS => (
	fov_desired => '90',
	sensitivity => ['not_valid'],
	net_fakelag => ['protected'],
	cl_predict  => ['unanswered'],
);

my $server   = DemoAdditions::Test::Server->new;
my $startMap = $server->map;
my %settings = (
	sm_etf2l_demoadd_client_cvars_timeout  => $TIMEOUT,
	sm_etf2l_demoadd_client_cvars_interval => $SLOW_INTERVAL,
);
my %before = $server->rcon->set_cvars(tf_allow_server_hibernation => 0, %settings);
defer {
	$server->run('tv_stoprecord');
	$server->leaveAll;
	$server->changeMap($startMap) unless $server->map eq $startMap;
	$server->rcon->set_cvars(%before);
}

my $player = $server->join(name => 'e2e cvars', cvar_answers => {%ANSWERS});
my $userId = $server->userId('e2e cvars');
$server->pass($ANSWER_WAIT);

subtest 'all five statuses' => \&checkStatuses;
subtest 'state at tick 0'   => \&checkState;
subtest 'change detection'  => \&checkChange;
subtest 'map change'        => \&checkMapChange;

done_testing;

sub checkStatuses () {
	my %answers = startingAnswers('e2e-client-cvars-statuses');

	is($answers{fov_desired},    [ 'ok',         '90' ], 'a value is ok with the value');
	is($answers{mat_fullbright}, [ 'notfound',   '' ],   'a cvar the client lacks is notfound');
	is($answers{sensitivity},    [ 'notvalid',   '' ],   'a command of the client is notvalid');
	is($answers{net_fakelag},    [ 'protected',  '' ],   'a cvar the client may not tell is protected');
	is($answers{cl_predict},     [ 'unanswered', '' ],   'no answer within the timeout is unanswered');
	return;
}

sub checkState () {
	my %answers = startingAnswers('e2e-client-cvars-state');

	is(scalar keys %answers, $LISTED, 'every listed cvar is in the demo at tick 0');
	return;
}

sub checkChange () {

	# The plugin schedules a player's next query when it asks: a player that
	# joins after the change gets the fast interval from the start.
	my %interval = $server->rcon->set_cvars(sm_etf2l_demoadd_client_cvars_interval => $FAST_INTERVAL);
	defer { $server->rcon->set_cvars(%interval); }
	my $changer = $server->join(name => 'e2e cvars change', cvar_answers => {%ANSWERS});
	defer { $server->leave($changer); }
	my $changerId = $server->userId('e2e cvars change');
	$server->pass($ANSWER_WAIT);

	$server->record('e2e-client-cvars-change');
	$server->pass(1);
	$changer->answer(fov_desired => '100');

	# One round of the list and a margin: the plugin looks at the players
	# every half second, so a query comes every half or whole second.
	$server->pass($LISTED * 1 + 3);
	my $demo  = $server->stop('e2e-client-cvars-change');
	my @later = grep { $_->{tick} > 0 } answers($demo, $changerId);

	is([ map { [ $_->{cvar}, $_->{status}, $_->{value} ] } @later ], [ [ 'fov_desired', 'ok', '100' ] ], 'only the changed answer is written again');
	return;
}

sub checkMapChange () {
	$player->answer(fov_desired => '110');
	$server->changeMap($OTHER_MAP);

	# SourceMod runs every plugin's config again at the map start.
	$server->rcon->set_cvars(%settings);
	$server->pass($ANSWER_WAIT);
	my %answers = startingAnswers('e2e-client-cvars-map');

	is($answers{fov_desired}, [ 'ok', '110' ], 'the client is asked again after a map change');
	return;
}

# The answers at demo tick 0 of a short recording, by cvar.
sub startingAnswers ($name) {
	$server->record($name);
	$server->pass(1);
	my $demo = $server->stop($name);
	return map { $_->{cvar} => [ $_->{status}, $_->{value} ] } grep { $_->{tick} == 0 } answers($demo, $userId);
}

sub answers ($demo, $user) {
	my $read = $demo->reader(players => [$user])->client_cvars;
	is($read->unknownRecords, {'client-cvars/answers' => 0}, 'answers of a format the tools know');
	return map { {tick => $_->tick, cvar => $_->cvar, status => $_->status, value => $_->value} } $read->cvars->@*;
}

__END__

=head1 NAME

client-cvars.t - End-to-end test of etf2l-demo-additions-client-cvars

=head1 SYNOPSIS

	server/mini.sh && prove -v t/client-cvars.t

=head1 DESCRIPTION

A headless player answers C<fov_desired> with 90, C<sensitivity> as not
valid, C<net_fakelag> as protected, C<cl_predict> not at all and every
other cvar as not found, while SourceTV records; the test reads
C<client-cvars/answers> back from the demos with the tools of F<tools/>; every
answer is of a format the tools know. It sets
C<tf_allow_server_hibernation 0>, C<sm_etf2l_demoadd_client_cvars_timeout 1>
and C<sm_etf2l_demoadd_client_cvars_interval 600> (so that only joins and
map changes ask; set again after the map change, whose start runs the
plugin's config), changes back to the map it started on and restores every
cvar it changes.

=over

=item all five statuses

At demo tick 0: C<ok> with the value, C<notfound>, C<notvalid>,
C<protected> and C<unanswered>, the last four without a value.

=item state at tick 0

Every one of the 25 listed cvars has its answer at demo tick 0 of a
recording started after the answers came.

=item change detection

A second player joins with the interval at 0.5 seconds (the plugin
schedules a player's next query when it asks, so the interval is set before
the join); its changed answer is written once with its new value within one
round of the list (25 seconds: the plugin looks at the players every half
second, so a query comes every half or whole second), and no other answer is
written again.

=item map change

An answer changed before a level change to koth_product_final (one of the
mini-server image's maps) is in the demo at tick 0 on the new map: the
client is asked again although the interval is 600 seconds.

=back

=head1 ENVIRONMENT

See L<DemoAdditions::Test::Server>: C<ETF2L_DEMO_ADDITIONS_E2E_HOST>,
C<_PORT>, C<_PASSWORD>, C<_ADDRESS>, C<_TABLES> and C<_CONTAINER>, with the
defaults of C<server/mini.sh>.

=cut
