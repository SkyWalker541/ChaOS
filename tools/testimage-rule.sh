#!/bin/sh
# A ChaOS test image's boot rule, put into its /etc/init.d/tortos
# (tools/chaos-image.sh, CHAOS_TEST_IMAGE): the image's files are copied
# onto the card whenever the card holds another build - a later test
# image, or one over a release - whatever the numbers say. A release's
# own rule (newer_seed: only a higher number) is unchanged, and a test
# image seeds one below its release, so that release takes over it. The
# card holds this build only when both its TESTIMAGE and its number are
# this image's: a release copied over a test image leaves the old
# TESTIMAGE behind (seed() only adds), and the same test image put back
# after it must still be taken (the separate review, 2026-12-11).
#
#   tools/testimage-rule.sh INIT
#
# newer_seed runs at every boot, so builtins only. make check-testimage
# runs it against the card in each case.
set -e
INIT=$1
[ -f "$INIT" ] || { echo "usage: $0 INIT" >&2; exit 2; }
grep -q '^	\[ -f "\$CARD/ChaOS/CHAOS" \] || return 0$' "$INIT" ||
	{ echo "$INIT: newer_seed has changed: check the test image's rule" >&2; exit 1; }
! grep -q 'ChaOS: a test image, over any other build on the card' "$INIT" ||
	{ echo "$INIT: the test image's rule is in already" >&2; exit 1; }
sed -i '/^	\[ -f "\$CARD\/ChaOS\/CHAOS" \] || return 0$/a\
	# ChaOS: a test image, over any other build on the card\
	if [ -f "$SEED/ChaOS/TESTIMAGE" ]; then\
		t= ; c=\
		read -r t < "$SEED/ChaOS/TESTIMAGE" || [ -n "$t" ]\
		[ ! -f "$CARD/ChaOS/TESTIMAGE" ] || read -r c < "$CARD/ChaOS/TESTIMAGE" || [ -n "$c" ]\
		[ "$t" = "$c" ] \&\& version_of "$CARD/ChaOS/VERSION" \&\& [ "$v" = "$SEED_V" ] || return 0\
	fi' "$INIT"
grep -q 'ChaOS: a test image, over any other build on the card' "$INIT" ||
	{ echo "$INIT: the test image's rule did not go in" >&2; exit 1; }
