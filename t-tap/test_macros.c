/*****************************************************************************
 *
 * test_macros.c - Test macro expansion and escaping
 *
 * Program: Nagios Core Testing
 * License: GPL
 *
 * First Written:   2013-05-21
 *
 * Description:
 *
 * Tests expansion of macros and escaping.
 *
 * License:
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 *****************************************************************************/

#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <glib.h>
#include "naemon/objects.h"
#include "naemon/macros.h"
#include "naemon/utils.h"
#include "naemon/nm_alloc.h"
#include "naemon/globals.h"
#include "lib/runcmd.h"
#include "tap.h"

#ifndef ARRAY_SIZE
# define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))
#endif

#define TEST_HOSTNAME "name'&%"
#define TEST_HOSTGROUPNAME "hostgroup name'&%"

/*****************************************************************************/
/*                             Local test environment                        */
/*****************************************************************************/

static struct host test_host = {
	.name = TEST_HOSTNAME,
	.address = "address'&%",
	.notes_url = "notes_url'&%($HOSTNOTES$)",
	.notes = "notes'&%\"($HOSTACTIONURL$)",
	.action_url = "action_url'&%",
	.plugin_output = "name'&%",
	.check_command = "check_command!3!\"Some output\""
};

static struct service test_service = {
	.description = "service description",
	.notes_url = "notes_url'&%($SERVICENOTES$)",
	.notes = "notes'&%\"($SERVICEACTIONURL$)",
	.action_url = "action_url'&%",
	.plugin_output = "name'&%",
	.check_command = "check_command!3!\"Some output\"",
	.current_state = 2,
};

static struct hostgroup test_hostgroup = {
	.group_name = TEST_HOSTGROUPNAME,
	.notes = "notes'&%\"($HOSTGROUPACTIONURL$)",
	.action_url = "action_url'&%",
};

static struct servicegroup test_servicegroup = {
	.group_name = "servicegroup name'&%",
	.notes = "notes'&%\"($SERVICEGROUPACTIONURL$)",
	.action_url = "action_url'&%",
};

/*****************************************************************************/
/*                             Helper functions                              */
/*****************************************************************************/

void init_environment(void)
{
	char *p;

	nm_free(illegal_output_chars);
	illegal_output_chars = strdup("'&\""); /* For this tests, remove ', " and & */

	/* This is a part of preflight check, which we can't run */
	for (p = illegal_output_chars; *p; p++) {
		illegal_output_char_map[(int) *p] = 1;
	}
	init_objects_host(1);
	init_objects_service(1);
	init_objects_hostgroup(1);
	test_service.host_name = test_host.name;
	test_service.host_ptr = &test_host;
	register_host(&test_host);
	register_service(&test_service);
	test_hostgroup.members = g_tree_new_full((GCompareDataFunc)my_strsorter, NULL, g_free, NULL);
	register_hostgroup(&test_hostgroup);
	add_host_to_hostgroup(&test_hostgroup, &test_host);
}

nagios_macros *setup_macro_object(void)
{
	nagios_macros *mac = (nagios_macros *) calloc(1, sizeof(nagios_macros));
	grab_service_macros_r(mac, &test_service);
	grab_hostgroup_macros_r(mac, &test_hostgroup);
	grab_servicegroup_macros_r(mac, &test_servicegroup);
	return mac;
}

#define RUN_MACRO_TEST(_STR, _EXPECT, _OPTS) \
	do { \
		if( OK == process_macros_r(mac, (_STR), &output, _OPTS ) ) {\
			ok( 0 == strcmp( output, _EXPECT ), "'%s': '%s' == '%s'", (_STR), output, (_EXPECT) ); \
		} else { \
			fail( "process_macros_r returns ERROR for " _STR ); \
		} \
		nm_free(output); \
	} while(0)

#define RUN_MACRO_TEST_EXPECT_SAME(_STR, _OPTS) \
	do { RUN_MACRO_TEST(_STR, _STR, _OPTS); } while (0)

/*****************************************************************************/
/*                             Tests                                         */
/*****************************************************************************/

void test_escaping(nagios_macros *mac)
{
	char *output;

	/* Nothing should be changed... options == 0 */
	RUN_MACRO_TEST("$HOSTNAME$ '&%", TEST_HOSTNAME " '&%", 0);

	/* Able to escape illegal macro chars in HOSTCHECKCOMMAND */
	RUN_MACRO_TEST("$HOSTCHECKCOMMAND$ '&%", "check_command!3!Some output '&%", STRIP_ILLEGAL_MACRO_CHARS);
	RUN_MACRO_TEST("$HOSTCHECKCOMMAND$ '&%", "check_command!3!\"Some output\" '&%", 0);

	RUN_MACRO_TEST("$HOSTNOTES$", "notes%(action_url%)", STRIP_ILLEGAL_MACRO_CHARS);
	RUN_MACRO_TEST("$HOSTNOTES$", "notes'&%\"(action_url'&%)", 0);

	RUN_MACRO_TEST("$SERVICENOTES$", "notes%(action_url%)", STRIP_ILLEGAL_MACRO_CHARS);
	RUN_MACRO_TEST("$SERVICENOTES$", "notes'&%\"(action_url'&%)", 0);

	RUN_MACRO_TEST("$HOSTGROUPNOTES$", "notes%(action_url%)", STRIP_ILLEGAL_MACRO_CHARS);
	RUN_MACRO_TEST("$HOSTGROUPNOTES$", "notes'&%\"(action_url'&%)", 0);

	RUN_MACRO_TEST("$SERVICEGROUPNOTES$", "notes%(action_url%)", STRIP_ILLEGAL_MACRO_CHARS);
	RUN_MACRO_TEST("$SERVICEGROUPNOTES$", "notes'&%\"(action_url'&%)", 0);

	/* Nothing should be changed... HOSTNAME doesn't accept STRIP_ILLEGAL_MACRO_CHARS */
	RUN_MACRO_TEST("$HOSTNAME$ '&%", TEST_HOSTNAME " '&%", STRIP_ILLEGAL_MACRO_CHARS);

	/* ' and & should be stripped from the macro, according to
	 * init_environment(), but not from the initial string
	 */
	RUN_MACRO_TEST("$HOSTOUTPUT$ '&%", "name% '&%", STRIP_ILLEGAL_MACRO_CHARS);

	/* $HOSTNAME$ should be url-encoded, but not the tailing chars */
	RUN_MACRO_TEST("$HOSTNAME$ '&%", "name%27%26%25 '&%",
	               URL_ENCODE_MACRO_CHARS);

	/* The notes in the notesurl should be url-encoded, no more encoding should
	 * exist
	 */
	RUN_MACRO_TEST("$HOSTNOTESURL$ '&%",
	               "notes_url'&%(notes%27%26%25%22%28action_url%27%26%25%29) '&%", 0);

	/* '& in the source string shouldn't be removed, because HOSTNOTESURL
	 * doesn't accept STRIP_ILLEGAL_MACRO_CHARS, as in the url. the macros
	 * included in the string should be url-encoded, and therefore not contain &
	 * and '
	 */
	RUN_MACRO_TEST("$HOSTNOTESURL$ '&%",
	               "notes_url'&%(notes%27%26%25%22%28action_url%27%26%25%29) '&%",
	               STRIP_ILLEGAL_MACRO_CHARS);

	/* This should double-encode some chars ($HOSTNOTESURL$ should contain
	 * url-encoded chars, and should itself be url-encoded
	 */
	RUN_MACRO_TEST("$HOSTNOTESURL$ '&%",
	               "notes_url%27%26%25%28notes%2527%2526%2525%2522%2528action_url%2527%2526%2525%2529%29 '&%",
	               URL_ENCODE_MACRO_CHARS);

	/* Test for escaped $ value($$) */
	RUN_MACRO_TEST("$$ '&%",
	               "$ '&%",
	               URL_ENCODE_MACRO_CHARS);

	/* Testing for invalid macro */
	RUN_MACRO_TEST_EXPECT_SAME("$IDONOTEXIST$ '&%", URL_ENCODE_MACRO_CHARS);

	/* Testing for incomplete macro */
	RUN_MACRO_TEST_EXPECT_SAME("we have an $ alone", URL_ENCODE_MACRO_CHARS);
}

static void test_ondemand_macros(nagios_macros *mac)
{
	char *output;

	/* first is invalid and shouldn't be substituted */
	RUN_MACRO_TEST_EXPECT_SAME("$SERVICESTATEID:" TEST_HOSTNAME ",service description$", 0);
	/* this is valid and should return the real value as a string */
	RUN_MACRO_TEST("$SERVICESTATEID:" TEST_HOSTNAME ":service description$", "2", 0);

	/* on demand hostgroup macro */
	RUN_MACRO_TEST("$HOSTSTATEID:" TEST_HOSTGROUPNAME ":,$", "0", 0);
	RUN_MACRO_TEST("$HOSTNAME:" TEST_HOSTGROUPNAME ":,$", TEST_HOSTNAME, 0);
}

/*****************************************************************************/
/*                             Main function                                 */
/*****************************************************************************/

/*****************************************************************************/
/*                  Simple command mode (quote_macros)                       */
/*****************************************************************************/

#define INJECTION_MARKER "/tmp/naemon-test-macros-injected"

/* run cmd through /bin/sh and return its stdout */
static char *run_shell(const char *cmd)
{
	char buf[4096];
	size_t len = 0, n;
	FILE *fp = popen(cmd, "r");

	if (fp == NULL)
		return strdup("<popen failed>");
	while (len < sizeof(buf) - 1 && (n = fread(buf + len, 1, sizeof(buf) - 1 - len, fp)) > 0)
		len += n;
	buf[len] = 0;
	pclose(fp);
	return strdup(buf);
}

/*
 * bash is /bin/sh on many distributions (in POSIX mode), it understands
 * more syntax than dash. Run cmd through it, if it is installed.
 */
#define BASH_PATH "/bin/bash"
static int have_bash(void)
{
	return access(BASH_PATH, X_OK) == 0;
}

static char *run_bash(const char *cmd)
{
	char *ret;

	/* pass cmd via the environment, so it needs no quoting for popen() */
	setenv("NAEMON_TEST_CMD", cmd, 1);
	ret = run_shell(BASH_PATH " --posix -c \"$NAEMON_TEST_CMD\"");
	unsetenv("NAEMON_TEST_CMD");
	return ret;
}

/* replace every \001 in pattern by value */
static char *fill_pattern(const char *pattern, const char *value)
{
	GString *s = g_string_new(NULL);
	char *ret;

	for (; *pattern; pattern++) {
		if (*pattern == '\001')
			g_string_append(s, value);
		else
			g_string_append_c(s, *pattern);
	}
	ret = strdup(s->str);
	g_string_free(s, TRUE);
	return ret;
}

/*
 * Expands $ARG1$ = value in tpl (which runs /usr/bin/printf '[%s]') and
 * checks that /bin/sh, bash and naemons own command splitter see exactly
 * the expected arguments: "[arg1][arg2]...".
 */
static void check_roundtrip(nagios_macros *mac, const char *tpl, const char *value, const char *expected)
{
	char *output = NULL, *got;
	char *argv[256], *env[256];
	int argc = 0, envc = 0, flags, i, good;
	GString *args;

	mac->argv[0] = (char *)value;
	ok(process_macros_r(mac, (char *)tpl, &output, SHELL_QUOTE_MACRO_CHARS) == OK, "template %s is expanded", tpl);
	mac->argv[0] = NULL;

	got = run_shell(output);
	ok(strcmp(got, expected) == 0, "sh: %s -> '%s' == '%s'", output, got, expected);
	free(got);

	if (have_bash()) {
		got = run_bash(output);
		ok(strcmp(got, expected) == 0, "bash: %s -> '%s' == '%s'", output, got, expected);
		free(got);
	}

	/* naemons workers execute it without a shell */
	flags = runcmd_cmd2strv(output, &argc, argv, &envc, env);
	args = g_string_new(NULL);
	for (i = 2; i < argc; i++)
		g_string_append_printf(args, "[%s]", argv[i]);
	good = ok(flags == 0 && envc == 0 && argc >= 2 && !strcmp(argv[0], "/usr/bin/printf") && !strcmp(argv[1], "[%s]") && !strcmp(args->str, expected),
	          "runcmd: %s -> flags %d, envc %d, args '%s' == '%s'", output, flags, envc, args->str, expected);
	g_string_free(args, TRUE);
	if (argc > 0)
		free(argv[0]);
	/*
	 * runcmd_cmd2strv() moves env[0] away from the start of its buffer for
	 * some broken command lines (e.g. 'x'y), only free it for good ones
	 */
	if (good)
		free(env[0]);

	nm_free(output);
}

static void test_simple_commands(nagios_macros *mac)
{
	char *output = NULL, *error = NULL;
	unsigned int i, j;
	command cmd = { 0 };
	const char *values[] = {
		"", "simple", "a b", "a;b", "a|b&c>d<e", "$(touch " INJECTION_MARKER ")",
		"`touch " INJECTION_MARKER "`", "a'b", "a\"b", "a\\", "\\", "\\'",
		"x\\' ; touch " INJECTION_MARKER " ; '", "x\" ; touch " INJECTION_MARKER " ; \"",
		"$HOME", "*", "~root", "-n", "a\nb\tc", "\n", "'\"'\"'", "\\\"\\$", "'\\''",
		"(touch " INJECTION_MARKER ")", "{X:=$(touch " INJECTION_MARKER ")}",
		"!!", "%s%n", "\\n\\t", " lead", "trail ", "a  b", "-w 1 -c 2", "x=1",
		"#comment", "a[$(touch " INJECTION_MARKER ")]", "$'\\x41'", "$[1+1]",
		/* lead bytes of GBK/Big5/Shift-JIS characters, followed by syntax */
		"\x81$(touch " INJECTION_MARKER ")", "\xbf\\`touch " INJECTION_MARKER "`",
		"\x81'; touch " INJECTION_MARKER "; '", "\xff\xfe",
	};
	/*
	 * expected output for a value, \001 stands for the value (without
	 * control characters), empty is the output for an empty value
	 */
	const struct {
		const char *tpl, *expected, *empty;
	} templates[] = {
		{ "$ARG1$", "[\001]", "" },
		{ "'$ARG1$'", "[\001]", "[]" },
		{ "\"$ARG1$\"", "[\001]", "[]" },
		{ "x$ARG1$y", "[x\001y]", "[xy]" },
		{ "--opt=$ARG1$", "[--opt=\001]", "[--opt=]" },
		{ "\"Host: $ARG1$ is down\"", "[Host: \001 is down]", "[Host:  is down]" },
		{ "'a'\"$ARG1$\"'b'", "[a\001b]", "[ab]" },
		{ "'it'\\''s' $ARG1$", "[it's][\001]", "[it's]" },
		{ "\"\\\\ \\\" \\` \\n\" $ARG1$$ARG1$", "[\\ \" ` \\n][\001\001]", "[\\ \" ` \\n]" },
		{ "'$$' a\\ b \"\" '' $ARG1$", "[$][a b][][][\001]", "[$][a b][][]" },
		{ "'a|b;c>d' '$$'x $ARG1$", "[a|b;c>d][$x][\001]", "[a|b;c>d][$x]" },
	};

	unlink(INJECTION_MARKER);

	/* every word is emitted in single quotes */
	mac->argv[0] = "a'b\\c";
	RUN_MACRO_TEST("/bin/cmd $ARG1$", "'/bin/cmd' 'a'\"'\"'b'\"\\\\\"'c'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("/bin/cmd \"x $ARG1$\"", "'/bin/cmd' 'x a'\"'\"'b'\"\\\\\"'c'", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = "";
	RUN_MACRO_TEST("/bin/cmd $ARG1$ -x", "'/bin/cmd' '-x'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("/bin/cmd '$ARG1$' -x", "'/bin/cmd' '' '-x'", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = "a\x01" "b\nc\x7f";
	RUN_MACRO_TEST("/bin/cmd $ARG1$", "'/bin/cmd' 'abc'", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = NULL;
	RUN_MACRO_TEST("/bin/cmd $NOSUCHMACRO$", "'/bin/cmd' '$NOSUCHMACRO$'", SHELL_QUOTE_MACRO_CHARS);
	/* without the option nothing changes */
	mac->argv[0] = "a;b";
	RUN_MACRO_TEST("/bin/cmd $ARG1$", "/bin/cmd a;b", 0);
	mac->argv[0] = NULL;

	/* $USERn$ is quoted as well, it may be used in the program path */
	macro_user[0] = "/usr/lib/plugins";
	macro_user[2] = "p'a$s&w\"d";
	RUN_MACRO_TEST("$USER1$/check_x -H $HOSTNAME$ -p $USER3$", "'/usr/lib/plugins/check_x' '-H' 'name'\"'\"'&%' '-p' 'p'\"'\"'a$s&w\"d'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("$USER1$/check_x -p $USER3$", "/usr/lib/plugins/check_x -p p'a$s&w\"d", 0);
	macro_user[0] = macro_user[2] = NULL;

	/* illegal_macro_output_chars (' & " in this test) are not stripped */
	RUN_MACRO_TEST("/bin/cmd $HOSTOUTPUT$", "/bin/cmd name%", STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS);
	RUN_MACRO_TEST("/bin/cmd $HOSTOUTPUT$", "'/bin/cmd' 'name'\"'\"'&%'", STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS | SHELL_QUOTE_MACRO_CHARS);

	/* an invalid command line is not expanded at runtime either */
	ok(process_macros_r(mac, "/bin/cmd $ARG1$ | /bin/sh", &output, SHELL_QUOTE_MACRO_CHARS) == ERROR && output && !*output, "invalid command line returns ERROR and an empty string");
	nm_free(output);

	/* round trip through sh, bash and runcmd_cmd2strv() */
	for (i = 0; i < ARRAY_SIZE(templates); i++) {
		char *tpl;

		nm_asprintf(&tpl, "/usr/bin/printf [%%s] start %s end", templates[i].tpl);
		ok(validate_quoted_command_line(tpl, &error) == OK, "valid: %s (%s)", tpl, error ? error : "");
		nm_free(error);
		for (j = 0; j < ARRAY_SIZE(values); j++) {
			char *clean = strdup(values[j]), *o = clean, *expected, *with_frame;
			const char *v;

			for (v = values[j]; *v; v++) {
				if ((unsigned char)*v >= 0x20 && *v != 0x7f)
					*o++ = *v;
			}
			*o = 0;
			expected = *clean ? fill_pattern(templates[i].expected, clean) : strdup(templates[i].empty);
			nm_asprintf(&with_frame, "[start]%s[end]", expected);
			check_roundtrip(mac, tpl, values[j], with_frame);
			free(with_frame);
			free(expected);
			free(clean);
		}
		nm_free(tpl);
	}
	ok(access(INJECTION_MARKER, F_OK) != 0, "no command was injected");
	unlink(INJECTION_MARKER);

	/* validation of command line templates */
	{
		const char *valid[] = {
			"$USER1$/check_ping -H $HOSTADDRESS$ -w '$ARG1$' -c \"$ARG2$\" -p 5",
			"/usr/bin/printf \"%b\" \"Host: $HOSTNAME$\\n\"",
			"/opt/bin/cake notification -q --hostname \"$HOSTNAME$\" --output \"$HOSTOUTPUT$\"",
			"$USER1$/check_x $USER2$ $USER3$/y",
			"./check_x $ARG1$",
			"/bin/echo '$$HOME' 'a|b' \"x;y\" a\\;b a#b",
			"/bin/echo {a,b} * ~ ! [x] %s",
			"/bin/echo $SERVICESTATEID:host:my service$",
			"/usr/bin/test -v $ARG1$",
			"  /bin/echo\t$ARG1$  ",
		};
		const char *invalid[] = {
			/* the program must be a path, never a builtin or keyword */
			"check_ping -H $HOSTADDRESS$",
			"php $USER1$/check.php",
			"let x=$ARG1$",
			"[[ $ARG1$ -gt 1 ]]",
			"test -v $ARG1$",
			"eval $ARG1$",
			"trap '/bin/x' EXIT",
			/* the program must not be chosen by a macro other than $USERn$ */
			"$ARG1$ -w 1",
			"$ARG1$/x",
			"/bin/$HOSTNAME$",
			"$USER1$$ARG1$/x",
			"FOO=/bin/x /bin/y",
			/* shell syntax */
			"/bin/echo $ARG1$ | /usr/bin/mail",
			"/bin/echo $ARG1$; /bin/x",
			"/bin/echo $ARG1$ && /bin/x",
			"/bin/echo $ARG1$ & /bin/x",
			"/bin/echo $ARG1$ > /tmp/x",
			"/bin/echo $ARG1$ 2>&1",
			"/bin/echo < /etc/passwd",
			"/bin/echo ( $ARG1$ )",
			"/bin/echo `/bin/id` $ARG1$",
			"/bin/echo \"`/bin/id`\"",
			"/bin/echo $$(/bin/id)",
			"/bin/echo $$HOME",
			"/bin/echo \"$$HOME\"",
			"/bin/echo \\$ARG1$",
			"/bin/echo \"\\$ARG1$\"",
			"/bin/echo $ARG1$ # comment",
			"/bin/echo $ARG1",
			"/bin/echo 'a",
			"/bin/echo \"a",
			"/bin/echo a\\",
			"/bin/echo a\nb",
			"/bin/echo a\\\nb",
			"",
			"   ",
		};

		for (i = 0; i < ARRAY_SIZE(valid); i++) {
			ok(validate_quoted_command_line(valid[i], &error) == OK && error == NULL, "valid: %s (%s)", valid[i], error ? error : "");
			nm_free(error);
		}
		for (i = 0; i < ARRAY_SIZE(invalid); i++) {
			ok(validate_quoted_command_line(invalid[i], &error) == ERROR && error != NULL, "invalid: %s: %s", invalid[i], error);
			nm_free(error);
		}
		ok(validate_quoted_command_line(NULL, &error) == OK && error == NULL, "NULL command line");
		ok(validate_quoted_command_line("/bin/echo |", NULL) == ERROR, "NULL error pointer");
	}

	/* $ARGn$: macros inside arguments are expanded verbatim, the whole argument is one word */
	cmd.name = "cmd";
	cmd.command_line = "/usr/bin/printf [%s] $ARG1$";
	cmd.quote_macros = 1;
	ok(command_macro_options(&cmd, 0) == SHELL_QUOTE_MACRO_CHARS, "quote_macros 1 enables quoting");
	get_raw_command_line_r(mac, &cmd, "cmd!$HOSTNAME$ -w 1", &output, command_macro_options(&cmd, 0));
	ok(mac->argv[0] && strcmp(mac->argv[0], TEST_HOSTNAME " -w 1") == 0, "ARG1 is expanded verbatim: '%s'", mac->argv[0]);
	{
		char *processed = NULL;
		process_macros_r(mac, output, &processed, command_macro_options(&cmd, 0));
		ok(strcmp(processed, "'/usr/bin/printf' '[%s]' 'name'\"'\"'&% -w 1'") == 0, "ARG1 inserted as one argument: %s", processed);
		nm_free(processed);
	}
	nm_free(output);
	clear_argv_macros_r(mac);
	get_raw_command_line_r(mac, &cmd, "cmd!$HOSTOUTPUT$", &output, STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS | SHELL_QUOTE_MACRO_CHARS);
	ok(mac->argv[0] && strcmp(mac->argv[0], "name'&%") == 0, "macro in ARG1 is not stripped in quoting mode: '%s'", mac->argv[0]);
	nm_free(output);
	clear_argv_macros_r(mac);
	get_raw_command_line_r(mac, &cmd, "cmd!$HOSTOUTPUT$", &output, STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS);
	ok(mac->argv[0] && strcmp(mac->argv[0], "name%") == 0, "macro in ARG1 is stripped without quoting mode: '%s'", mac->argv[0]);
	nm_free(output);
	clear_argv_macros_r(mac);

	/* global default and per command override */
	cmd.quote_macros = -1;
	quote_command_macros = FALSE;
	ok(command_macro_options(&cmd, STRIP_ILLEGAL_MACRO_CHARS) == STRIP_ILLEGAL_MACRO_CHARS, "global default off");
	quote_command_macros = TRUE;
	ok(command_macro_options(&cmd, STRIP_ILLEGAL_MACRO_CHARS) == (STRIP_ILLEGAL_MACRO_CHARS | SHELL_QUOTE_MACRO_CHARS), "global default on");
	cmd.quote_macros = 0;
	ok(command_macro_options(&cmd, STRIP_ILLEGAL_MACRO_CHARS | SHELL_QUOTE_MACRO_CHARS) == STRIP_ILLEGAL_MACRO_CHARS, "quote_macros 0 overrides global default");
	quote_command_macros = FALSE;

	/* process_command_line_r() applies the quoting of the command by itself */
	{
		char *processed = NULL;

		cmd.quote_macros = 1;
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == OK && !strcmp(processed, "'/usr/bin/printf' '[%s]' 'a; b'"), "process_command_line_r quotes with quote_macros 1: %s", processed);
		nm_free(processed);

		cmd.quote_macros = 0;
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == OK && !strcmp(processed, "/usr/bin/printf [%s] a; b"), "process_command_line_r does not quote with quote_macros 0: %s", processed);
		nm_free(processed);

		cmd.quote_macros = -1;
		quote_command_macros = TRUE;
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == OK && !strcmp(processed, "'/usr/bin/printf' '[%s]' 'a; b'"), "process_command_line_r follows the global default: %s", processed);
		nm_free(processed);
		quote_command_macros = FALSE;

		/* an invalid command line is not executed */
		cmd.quote_macros = 1;
		cmd.command_line = "/usr/bin/printf [%s] $ARG1$ | /bin/sh";
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == ERROR && processed == NULL, "process_command_line_r rejects an invalid command line");
		nm_free(processed);
		clear_argv_macros_r(mac);
	}
}

int main(void)
{
	nagios_macros *mac;

	/* the number of tests depends on whether bash is installed */
	plan_no_plan();

	reset_variables();
	init_environment();

	mac = setup_macro_object();

	test_escaping(mac);
	test_ondemand_macros(mac);
	test_simple_commands(mac);

	free(mac);

	return exit_status();
}
