#!/usr/bin/env perl
# Copyright 2026 ETF2L Contributors, davenonymous
#
# The end-to-end test of etf2l-demo-additions-server-info against a running
# server with all five plugins and the test plugin
# etf2l-demo-additions-fails-to-load, such as tf2-mini-server. The test
# changes a cvar and unloads and loads a plugin while SourceTV records, and
# reads server-info/server back from the demos. See the POD at the end.

use v5.36;
use FindBin qw($RealBin);
use lib "$RealBin/lib", "$RealBin/../tools/lib";

use Readonly;
use Syntax::Keyword::Defer;
use Test2::V0;

use DemoAdditions::Test::Server;

Readonly my $LISTED_CVAR    => 'sv_gravity';
Readonly my $LISTED         => 25;
Readonly my $CHANGED        => 700;
Readonly my $PLUGIN         => 'etf2l-demo-additions-networking';
Readonly my $SERVER_INFO    => 'etf2l-demo-additions-server-info';
Readonly my $FAILING_PLUGIN => 'etf2l-demo-additions-fails-to-load';
Readonly my $SCAN_SECONDS   => 5;
Readonly my $CLOCK_SECONDS  => 60;

my $server = DemoAdditions::Test::Server->new;
my %before = $server->rcon->set_cvars(tf_allow_server_hibernation => 0, $LISTED_CVAR => $server->rcon->cvar($LISTED_CVAR));
defer {
	$server->run('tv_stoprecord');
	$server->run("sm plugins load $PLUGIN") unless $server->run('sm plugins list') =~ /\Q"ETF2L Demo Additions Networking"\E/;
	$server->rcon->set_cvars(%before);
}

subtest 'basics at tick 0'       => \&checkBasics;
subtest 'cvar change'            => \&checkCvarChange;
subtest 'plugins and extensions' => \&checkPluginsAndExtensions;
subtest 'without smcrypto'       => \&checkWithoutCrypto;

done_testing;

sub checkBasics () {
	my $started = time;
	my $start   = startingInfo('e2e-server-info-basics');
	my %info    = $start->info->%*;
	my %cvars   = $start->cvars->%*;

	is($info{map},      'cp_badlands',                     'the map');
	is($info{tickrate}, '67',                              'the tick rate, rounded');
	is($info{hostname}, $server->rcon->cvar('hostname'),   'the hostname');
	like($info{sourcemod}, qr/^1\.12\./, 'the SourceMod version');
	like($info{metamod},   qr/^1\.12\./, 'the Metamod:Source version');
	ok(abs($info{recorded} - $started) < $CLOCK_SECONDS, 'the Unix time the recording started');
	is($cvars{$LISTED_CVAR},   $server->rcon->cvar($LISTED_CVAR), 'a listed cvar with its value');
	is(scalar(keys %cvars),    $LISTED,                           'every listed cvar the server has');
	ok(!exists $cvars{rcon_password} && !exists $cvars{sv_password}, 'no cvar that is not listed');
	is($start->unknownRecords, {'server-info/server' => 0}, 'records of a format the tools know');
	return;
}

sub checkCvarChange () {
	$server->record('e2e-server-info-cvar');
	$server->pass(1);
	$server->run("$LISTED_CVAR $CHANGED");
	$server->pass(1);
	my $demo    = $server->stop('e2e-server-info-cvar');
	my @changes = grep { $_->kind eq 'cvar' && $_->name eq $LISTED_CVAR } $demo->reader->server_info->changes->@*;

	is([ map { $_->value } @changes ], [$CHANGED], 'the change is written at its tick');
	return;
}

sub checkPluginsAndExtensions () {
	my $start   = startingInfo('e2e-server-info-plugins');
	my $plugin  = $start->plugins->{"$PLUGIN.smx"};
	my ($version) = $server->run("sm plugins info $PLUGIN") =~ /^\s*Version: (\S+)/m;
	is(
		defined $plugin ? [ $plugin->name, $plugin->version, $plugin->author, $plugin->status, $plugin->sha256 ] : undef,
		[ 'ETF2L Demo Additions Networking', $version,'ETF2L Contributors, davenonymous', 'running', $server->sha256("addons/sourcemod/plugins/$PLUGIN.smx") ],
		'a loaded plugin by its file with its name, version, author, status and SHA-256'
	);
	like($server->run('sm plugins list'), qr/<Error> "ETF2L Demo Additions Fails To Load"/, 'the server has a plugin that failed while it loaded');
	ok(!exists $start->plugins->{"$FAILING_PLUGIN.smx"}, 'which is not written');
	for my $extension (qw(demoadddata sdktools)) {
		my $file    = "addons/sourcemod/extensions/$extension.ext.2.tf2.so";
		my $running = $start->extensions->{"$extension.ext"};
		is(defined $running ? [ $running->file, $running->sha256 ] : undef, [ $file, $server->sha256($file) ], "$extension.ext running with its file and its SHA-256");
	}

	$server->record('e2e-server-info-unload');
	$server->pass(1);
	$server->run("sm plugins unload $PLUGIN");
	$server->pass($SCAN_SECONDS + 1);
	$server->run("sm plugins load $PLUGIN");
	$server->pass($SCAN_SECONDS + 1);
	my $demo    = $server->stop('e2e-server-info-unload');
	my @changes = map { $_->isRemoved ? 'removed' : $_->value->status } grep { $_->kind eq 'plugin' && $_->name eq "$PLUGIN.smx" } $demo->reader->server_info->changes->@*;

	is(\@changes, [ 'removed', 'running' ], 'an unloaded plugin is removed and written again once it is loaded');
	return;
}

sub checkWithoutCrypto () {
	my ($number) = $server->run('sm exts list') =~ /^\[(\d+)\] SMCrypto /m;
	ok($number, 'smcrypto runs') or return;
	$server->run("sm exts unload $number");
	defer { $server->run('sm exts load smcrypto.ext'); $server->run("sm plugins reload $SERVER_INFO") }
	$server->run("sm plugins unload $PLUGIN");
	$server->pass($SCAN_SECONDS + 1);
	$server->run("sm plugins load $PLUGIN");
	$server->pass($SCAN_SECONDS + 1);
	my $plugin = startingInfo('e2e-server-info-no-crypto')->plugins->{"$PLUGIN.smx"};

	is(defined $plugin ? $plugin->sha256 : undef, '', 'a plugin written again has an empty SHA-256');
	return;
}

# The server info of a short recording, as it was at its start.
sub startingInfo ($name) {
	$server->record($name);
	$server->pass(1);
	return $server->stop($name)->reader->server_info;
}

__END__

=head1 NAME

server-info.t - End-to-end test of etf2l-demo-additions-server-info

=head1 SYNOPSIS

	server/mini.sh && prove -v t/server-info.t

=head1 DESCRIPTION

Records demos while it changes a listed cvar, unloads and loads a plugin and
unloads the optional extension smcrypto, and reads C<server-info/server> back from
them with the tools of F<tools/>. The server needs the test plugin C<etf2l-demo-additions-fails-to-load>
of C<tests/>, which fails at every start, and the extension smcrypto. It sets C<tf_allow_server_hibernation 0>, loads the unloaded
plugin again if a check left it out and restores every cvar it changes.

=over

=item basics at tick 0

The map (cp_badlands), the tick rate 67, the hostname, the SourceMod and
Metamod:Source versions, the Unix time the recording started (within a
minute), the 25 listed cvars with their values (C<sv_gravity> as the
server has it), no unlisted cvar such as C<rcon_password>, and every record
of a format the tools know.

=item cvar change

Setting C<sv_gravity> to 700 during the recording writes one change with
the new value after demo tick 0.

=item plugins and extensions

At demo tick 0: etf2l-demo-additions-networking with its file, name,
version, author, status C<running> and the SHA-256 of its file; no record of
the plugin that failed to load, which the server lists with an error;
C<demoadddata.ext> and C<sdktools.ext> with the files SourceMod loads for
them and their SHA-256. Unloading the plugin during the recording
removes it within the 5 seconds of a scan, loading it again writes it with
C<running>.

=item without smcrypto

With the extension unloaded, a plugin written again has an empty SHA-256.
Loads the extension and reloads the plugin afterwards.

=back

=head1 ENVIRONMENT

See L<DemoAdditions::Test::Server>: C<ETF2L_DEMO_ADDITIONS_E2E_HOST>,
C<_PORT>, C<_PASSWORD>, C<_ADDRESS>, C<_TABLES> and C<_CONTAINER>, with the
defaults of C<server/mini.sh>.

=cut
