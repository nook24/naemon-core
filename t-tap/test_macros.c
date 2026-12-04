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
#include "naemon/objects.h"
#include "naemon/macros.h"
#include "naemon/utils.h"
#include "naemon/nm_alloc.h"
#include "naemon/globals.h"
#include "lib/runcmd.h"
#include "tap.h"
#include <unistd.h>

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
/*                        Shell quoting of macros                            */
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

static char *strip_ctrl(const char *in)
{
	char *out = strdup(in), *o = out;
	for (; *in; in++) {
		if ((unsigned char)*in >= 0x20 && *in != 0x7f)
			*o++ = *in;
	}
	*o = 0;
	return out;
}

/*
 * Expands $ARG1$ = value inside the template with shell quoting and makes
 * sure that both /bin/sh and naemons own command splitter see exactly the
 * value (without control chars) as data, enclosed by prefix and suffix.
 */
static void check_quoted_roundtrip(nagios_macros *mac, const char *tpl, const char *prefix, const char *value, const char *suffix)
{
	char *output = NULL, *clean, *expected_arg, *expected_sh, *got;
	char *argv[256], *env[256];
	int argc = 0, envc = 0, flags;

	mac->argv[0] = (char *)value;
	process_macros_r(mac, (char *)tpl, &output, SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = NULL;

	clean = strip_ctrl(value);
	nm_asprintf(&expected_arg, "%s%s%s", prefix, clean, suffix);
	nm_asprintf(&expected_sh, "[%s]", expected_arg);

	got = run_shell(output);
	ok(strcmp(got, expected_sh) == 0, "sh: template %s, value '%s' -> cmd %s -> '%s' == '%s'", tpl, value, output, got, expected_sh);
	free(got);

	if (have_bash()) {
		got = run_bash(output);
		ok(strcmp(got, expected_sh) == 0, "bash: template %s, value '%s' -> cmd %s -> '%s' == '%s'", tpl, value, output, got, expected_sh);
		free(got);
	}

	flags = runcmd_cmd2strv(output, &argc, argv, &envc, env);
	if (flags) {
		/* runcmd_open() would hand this to /bin/sh, which is tested above */
		ok(1, "runcmd: cmd %s is executed via /bin/sh (flags %d)", output, flags);
	} else {
		ok(argc == 3 && strcmp(argv[2], expected_arg) == 0, "runcmd: cmd %s -> argc %d, argv[2] '%s' == '%s'", output, argc, argc > 2 ? argv[2] : "", expected_arg);
	}
	if (argc > 0)
		free(argv[0]);
	free(env[0]);

	free(clean);
	free(expected_arg);
	free(expected_sh);
	nm_free(output);
}

static void test_shell_quoting(nagios_macros *mac)
{
	char *output;
	char *error = NULL;
	unsigned int i, j;
	command cmd = { 0 };
	const char *values[] = {
		"", "simple", "a b", "a;b", "a|b&c>d<e", "$(touch " INJECTION_MARKER ")",
		"`touch " INJECTION_MARKER "`", "a'b", "a\"b", "a\\", "\\'",
		"x\\' ; touch " INJECTION_MARKER " ; '", "x\" ; touch " INJECTION_MARKER " ; \"",
		"$HOME", "*", "~root", "-n", "a\nb\tc", "'\"'\"'", "\\\"\\$",
		"(touch " INJECTION_MARKER ")", "{HOME}", "{X:=$(touch " INJECTION_MARKER ")}",
		"!!", "a!b", "%s%n", "\\n\\t", " lead", "trail ", "a  b",
		"'\\''", "'\\'' ; touch " INJECTION_MARKER " ; '\\''",
	};
	const struct {
		const char *tpl, *prefix, *suffix;
	} templates[] = {
		{ "printf '[%s]' $ARG1$", "", "" },
		{ "printf '[%s]' x$ARG1$y", "x", "y" },
		{ "printf '[%s]' 'x$ARG1$y'", "x", "y" },
		{ "printf '[%s]' \"x$ARG1$y\"", "x", "y" },
		{ "printf '[%s]' 'x'\"$ARG1$\"'y'", "x", "y" },
		/* a literal $ ($$) directly in front of a macro must stay literal */
		{ "printf '[%s]' $$$ARG1$", "$", "" },
		{ "printf '[%s]' \"$$$ARG1$\"", "$", "" },
		{ "printf '[%s]' '$$$ARG1$'", "$", "" },
		/* the classic '\'' idiom in the template around a macro */
		{ "printf '[%s]' 'it'\\''s $ARG1$'", "it's ", "" },
		{ "printf '[%s]' 'a'\\''$ARG1$'\\''b'", "a'", "'b" },
	};

	unlink(INJECTION_MARKER);

	/* exact output per context */
	mac->argv[0] = "a'b\\c";
	RUN_MACRO_TEST("cmd $ARG1$", "cmd 'a'\"'\"'b'\"\\\\\"'c'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd '$ARG1$'", "cmd 'a'\"'\"'b'\"\\\\\"'c'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd \"$ARG1$\"", "cmd \"\"'a'\"'\"'b'\"\\\\\"'c'\"\"", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = "$x`y\"";
	RUN_MACRO_TEST("cmd \"$ARG1$\"", "cmd \"\"'$x`y\"'\"\"", SHELL_QUOTE_MACRO_CHARS);
	/*
	 * no backslash escapes inside double quotes: with bash in a GBK/Big5/
	 * Shift-JIS locale 0x81 plus an escaping backslash form one character
	 */
	mac->argv[0] = "\x81$(id)";
	RUN_MACRO_TEST("cmd \"Host: $ARG1$ down\"", "cmd \"Host: \"'\x81$(id)'\" down\"", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = "";
	RUN_MACRO_TEST("cmd \"x$ARG1$y\"", "cmd \"xy\"", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd $ARG1$", "cmd ''", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = NULL;
	RUN_MACRO_TEST("cmd $ARG1$ x", "cmd '' x", SHELL_QUOTE_MACRO_CHARS);
	/* without the option nothing changes */
	mac->argv[0] = "a;b";
	RUN_MACRO_TEST("cmd $ARG1$", "cmd a;b", 0);
	/* a template backslash must not escape the quoted value */
	RUN_MACRO_TEST("cmd x\\$ARG1$", "cmd x'a;b'", SHELL_QUOTE_MACRO_CHARS);
	/* a template $ directly in front of the value must not start an expansion */
	mac->argv[0] = "(id)";
	RUN_MACRO_TEST("cmd \"$$$ARG1$\"", "cmd \"\\$\"'(id)'\"\"", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd $$$ARG1$", "cmd \\$'(id)'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd '$$$ARG1$'", "cmd '$(id)'", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = NULL;

	/*
	 * defense in depth: even without config validation, a value is never
	 * inserted inside (or after) a command substitution
	 */
	mac->argv[0] = "x; touch " INJECTION_MARKER;
	RUN_MACRO_TEST("echo `echo $ARG1$`", "echo `echo ''`", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("echo \"`echo $ARG1$`\"", "echo \"`echo `\"", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("echo `echo '$ARG1$'`", "echo `echo ''`", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("echo $$(echo $ARG1$)", "echo $(echo '')", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("echo \"$${X:-$ARG1$}\"", "echo \"${X:-}\"", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("echo `date` $ARG1$", "echo `date` ''", SHELL_QUOTE_MACRO_CHARS);
	/* a macro in front of the substitution is inserted as usual */
	RUN_MACRO_TEST("echo $ARG1$ `date`", "echo 'x; touch " INJECTION_MARKER "' `date`", SHELL_QUOTE_MACRO_CHARS);
	{
		const char *subst_tpls[] = {
			"echo `echo $ARG1$`", "echo \"`echo $ARG1$`\"", "echo `echo \"$ARG1$\"`",
			"echo `echo '$ARG1$'`", "echo $$(echo $ARG1$)", "echo \"$$(echo $ARG1$)\"",
			"echo $$(echo `echo $ARG1$`)", "echo $${X:-$ARG1$}", "echo $$((1+$ARG1$))",
		};
		const char *subst_values[] = {
			"x; touch " INJECTION_MARKER, "x`touch " INJECTION_MARKER "`", "$(touch " INJECTION_MARKER ")",
			"x' ; touch " INJECTION_MARKER " ; '", "x\" ; touch " INJECTION_MARKER " ; \"", "\\`touch " INJECTION_MARKER "\\`",
		};
		unsigned int k, l;
		unlink(INJECTION_MARKER);
		for (k = 0; k < sizeof(subst_tpls) / sizeof(subst_tpls[0]); k++) {
			for (l = 0; l < sizeof(subst_values) / sizeof(subst_values[0]); l++) {
				char *expanded = NULL, *ignored;
				mac->argv[0] = (char *)subst_values[l];
				process_macros_r(mac, (char *)subst_tpls[k], &expanded, SHELL_QUOTE_MACRO_CHARS);
				ignored = run_shell(expanded);
				free(ignored);
				ok(access(INJECTION_MARKER, F_OK) != 0, "no injection via substitution: %s with '%s' -> %s", subst_tpls[k], subst_values[l], expanded);
				unlink(INJECTION_MARKER);
				nm_free(expanded);
			}
		}
	}
	mac->argv[0] = NULL;
	/* escaped dollars and unknown macros are template text */
	RUN_MACRO_TEST("cmd $$ $IDONOTEXIST$", "cmd $ $IDONOTEXIST$", SHELL_QUOTE_MACRO_CHARS);
	/* $USERn$ macros are quoted as well, as path prefix they stay one word */
	macro_user[0] = "/usr/lib/plugins";
	RUN_MACRO_TEST("$USER1$/check_x -H $HOSTNAME$", "'/usr/lib/plugins'/check_x -H 'name'\"'\"'&%'", SHELL_QUOTE_MACRO_CHARS);
	/* passwords with special chars arrive unmodified */
	macro_user[2] = "p'a$s&w\"d";
	RUN_MACRO_TEST("cmd -p $USER3$", "cmd -p 'p'\"'\"'a$s&w\"d'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd -p \"$USER3$\"", "cmd -p \"\"'p'\"'\"'a$s&w\"d'\"\"", SHELL_QUOTE_MACRO_CHARS);
	/* a value containing quotes does not change the template context */
	macro_user[1] = "'";
	mac->argv[0] = "a b";
	RUN_MACRO_TEST("cmd $USER2$x$USER2$ $ARG1$", "cmd ''\"'\"''x''\"'\"'' 'a b'", SHELL_QUOTE_MACRO_CHARS);
	/* without quoting $USERn$ is inserted verbatim as before */
	RUN_MACRO_TEST("$USER1$/check_x -p $USER3$", "/usr/lib/plugins/check_x -p p'a$s&w\"d", 0);
	macro_user[0] = macro_user[1] = macro_user[2] = NULL;
	mac->argv[0] = NULL;

	/* /bin/sh and runcmd_cmd2strv see exactly the value */
	for (i = 0; i < sizeof(templates) / sizeof(templates[0]); i++) {
		for (j = 0; j < sizeof(values) / sizeof(values[0]); j++) {
			check_quoted_roundtrip(mac, templates[i].tpl, templates[i].prefix, values[j], templates[i].suffix);
		}
	}
	ok(access(INJECTION_MARKER, F_OK) != 0, "no command was injected");
	unlink(INJECTION_MARKER);

	/* $ARGn$: macros inside arguments are expanded verbatim, the whole argument is quoted */
	cmd.name = "cmd";
	cmd.command_line = "printf '[%s]' $ARG1$";
	cmd.quote_macros = 1;
	ok(command_macro_options(&cmd, 0) == SHELL_QUOTE_MACRO_CHARS, "quote_macros 1 enables quoting");
	get_raw_command_line_r(mac, &cmd, "cmd!$HOSTNAME$ -w 1", &output, command_macro_options(&cmd, 0));
	ok(mac->argv[0] && strcmp(mac->argv[0], TEST_HOSTNAME " -w 1") == 0, "ARG1 is expanded unquoted: '%s'", mac->argv[0]);
	{
		char *processed = NULL;
		process_macros_r(mac, output, &processed, command_macro_options(&cmd, 0));
		ok(strcmp(processed, "printf '[%s]' 'name'\"'\"'&% -w 1'") == 0, "ARG1 inserted as one argument: %s", processed);
		nm_free(processed);
	}
	nm_free(output);
	clear_argv_macros_r(mac);

	/*
	 * illegal_macro_output_chars (' & " in this test) are not stripped in
	 * quoting mode, neither directly nor inside $ARGn$, but still without it
	 */
	RUN_MACRO_TEST("cmd $HOSTOUTPUT$", "cmd name%", STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd $HOSTOUTPUT$", "cmd 'name'\"'\"'&%'", STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS | SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd \"$HOSTOUTPUT$\"", "cmd \"\"'name'\"'\"'&%'\"\"", STRIP_ILLEGAL_MACRO_CHARS | ESCAPE_MACRO_CHARS | SHELL_QUOTE_MACRO_CHARS);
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
		cmd.command_line = "printf '[%s]' $ARG1$";

		cmd.quote_macros = 1;
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == OK && !strcmp(processed, "printf '[%s]' 'a; b'"), "process_command_line_r quotes with quote_macros 1: %s", processed);
		nm_free(processed);

		cmd.quote_macros = 0;
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == OK && !strcmp(processed, "printf '[%s]' a; b"), "process_command_line_r does not quote with quote_macros 0: %s", processed);
		nm_free(processed);

		cmd.quote_macros = -1;
		quote_command_macros = TRUE;
		ok(process_command_line_r(mac, &cmd, "cmd!a; b", &processed, STRIP_ILLEGAL_MACRO_CHARS, 0, "test") == OK && !strcmp(processed, "printf '[%s]' 'a; b'"), "process_command_line_r follows the global default: %s", processed);
		nm_free(processed);
		quote_command_macros = FALSE;

		cmd.quote_macros = 1;
		cmd.command_line = "printf '[%s]' $ARG1$";
		clear_argv_macros_r(mac);
	}

	/* validation of command line templates */
	ok(validate_quoted_command_line("$USER1$/check_ping -H $HOSTADDRESS$ -w '$ARG1$' -c \"$ARG2$\"", &error) == OK, "valid template");
	ok(validate_quoted_command_line("/usr/bin/printf \"%b\" \"Host: $HOSTNAME$\\n\" | /usr/bin/mail -s \"$HOSTNAME$\" $CONTACTEMAIL$", &error) == OK, "notification template with pipe is valid");
	ok(validate_quoted_command_line("echo $$HOME '$$(x)' $ARG1$", &error) == OK, "escaped dollars and quoted substitutions are fine");
	ok(validate_quoted_command_line("echo '$ARG1$", &error) == ERROR && error != NULL, "unbalanced single quotes: %s", error);
	nm_free(error);
	/* '\'' alone is no valid shell code: the backslash is literal inside single quotes */
	ok(validate_quoted_command_line("echo '\\''", &error) == ERROR && error != NULL, "echo '\\'' is unbalanced: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo 'it'\\''s $ARG1$'", &error) == OK, "'\\'' idiom inside a single quoted string is valid");
	/* '#' starts a comment only at the start of an unquoted word */
	ok(validate_quoted_command_line("/bin/echo $HOSTADDRESS$ # it's a comment", &error) == OK, "quotes inside a comment are ignored");
	ok(validate_quoted_command_line("/bin/echo $HOSTADDRESS$;# it's a comment", &error) == OK, "comment after ;");
	ok(validate_quoted_command_line("/bin/echo a#'$ARG1$", &error) == ERROR, "# inside a word is no comment");
	nm_free(error);
	ok(validate_quoted_command_line("/bin/echo \\# it's $ARG1$", &error) == ERROR, "escaped # is no comment");
	nm_free(error);
	ok(validate_quoted_command_line("/bin/echo \"# it's $ARG1$\"", &error) == OK, "# inside double quotes is no comment");
	mac->argv[0] = "a b";
	RUN_MACRO_TEST("cmd $ARG1$ # it's $ARG1$", "cmd 'a b' # it's 'a b'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("cmd a#'$ARG1$'", "cmd a#'a b'", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = NULL;
	ok(validate_quoted_command_line("echo \"$ARG1$", &error) == ERROR && error != NULL, "unbalanced double quotes: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo `echo $ARG1$`", &error) == ERROR && error != NULL, "macro in backticks: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo \"$$(echo $ARG1$)\"", &error) == ERROR && error != NULL, "macro in $(...): %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo $${X:-$ARG1$}", &error) == ERROR && error != NULL, "macro in ${...}: %s", error);
	nm_free(error);
	/* an unescaped $( ${ $(( swallows the following macro */
	ok(validate_quoted_command_line("echo $(touch /tmp/x) $HOSTADDRESS$", &error) == ERROR && error != NULL, "unescaped $( swallows macro: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo ${HOME} $ARG1$", &error) == ERROR && error != NULL, "unescaped ${ swallows macro: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo $((1+1)) $ARG1$", &error) == ERROR && error != NULL, "unescaped $(( swallows macro: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo '$(x)' $ARG1$", &error) == ERROR && error != NULL, "unescaped $( inside single quotes swallows macro as well: %s", error);
	nm_free(error);
	ok(validate_quoted_command_line("echo $(date)", &error) == OK, "unescaped $( without following macro is emitted verbatim");
	ok(validate_quoted_command_line("echo $$(date) $$HOME", &error) == OK, "escaped $$( without macro is fine");
	ok(validate_quoted_command_line("echo $ARG1$ # $(x) $ARG2$", &error) == OK, "$( inside a comment is ignored");
}

/*
 * bash specific syntax: $'...' (ANSI-C quoting) and $[...] (arithmetic) are
 * rejected, and so are contexts in which bash evaluates values
 * arithmetically ([[ ]], (( )), let, declare, typeset and array
 * subscripts). With bash as /bin/sh they allowed command injection through
 * correctly quoted values.
 */
static void test_bash_specifics(nagios_macros *mac)
{
	char *output = NULL, *error = NULL;
	unsigned int i, j;
	const char *rejected[] = {
		/* bash reads $'\'' as a complete string, dash as $ + '\' + opening ' */
		"/bin/echo $$'\\'' $ARG1$ \\'",
		"/bin/echo $$'x' $ARG1$",
		"/bin/echo $$'x'$ARG1$",
		"/bin/echo $$[ $ARG1$ ]",
		"/bin/echo \"$$[ $ARG1$ ]\"",
		/* unescaped $[ swallows the following macro */
		"/bin/echo $[ $ARG1$ ]",
		/* bash evaluates these contexts arithmetically */
		"[[ $ARG1$ -eq 1 ]]",
		"[[ \"$ARG1$\" -eq 1 ]]",
		"/bin/true && [[ $ARG1$ -eq 1 ]]",
		"if [[ $ARG1$ -eq 1 ]]; then /bin/true; fi",
		"(( $ARG1$ ))",
		"/bin/true;((x=$ARG1$))",
		"let x=$ARG1$",
		"declare -i x=$ARG1$",
		"typeset -i x=$ARG1$",
		/* array subscripts are evaluated arithmetically as well */
		"arr[$ARG1$]=1",
		"/bin/true && arr[$ARG1$]=1",
		"unset 'a[$ARG1$]'",
		"/bin/true && unset 'a[$ARG1$]'",
		"a[0][$ARG1$]=1",
		/* also rejected inside double quotes: the word passed on may be a subscript */
		"/bin/echo \"a[$ARG1$]\"",
		"f() { local -i n=$ARG1$; }; f",
		/*
		 * Arithmetic contexts are rejected together with any macro, in any
		 * order, as the value can reach them through a variable.
		 */
		"X=$ARG1$; [[ $$X -gt 1 ]]",
		"X=\"$ARG1$\"; [[ $$X -eq 0 ]] && /bin/true",
		"X=$ARG1$; (( X > 1 ))",
		"X=$ARG1$; let y=X+1",
		"X=$ARG1$; /bin/echo $$((X+1))",
		"X=$ARG1$; /bin/echo \"$$((X+1))\"",
		"X=$ARG1$; /bin/echo $$[X]",
		"X=$ARG1$; /bin/echo $${Y:X:1}",
		"X=$ARG1$; a[X]=1",
		"X=$ARG1$; a[X]+=1",
		"X=$ARG1$; f() { local -i n=X; }; f",
		"a=([$ARG1$]=x)",
		"X=$ARG1$; a=([X]=x)",
		"X=$ARG1$; a+=([X]=x)",
		/* lexical detection, also where bash would not evaluate it */
		"/bin/echo $ARG1$ [[ x",
		"/bin/echo a[0]=1 $ARG1$",
	};
	const char *clean[] = {
		"[ $ARG1$ -eq 1 ]",
		"/bin/echo \"$$'x'\" $ARG1$",
		"/bin/echo '$$[' $ARG1$",
		"/bin/echo \"[[ ((\" $ARG1$",
		"/bin/echo letter $ARG1$",
		"/bin/echo my_let $ARG1$",
		"/bin/echo ( ( $ARG1$ ) )",
		"/bin/echo $ARG1$ # let $ARG2$",
		"/bin/echo a[0] $ARG1$",
		"/bin/echo $ARG1$ '[[ x'",
	};
	const char *values[] = {
		"x; touch " INJECTION_MARKER,
		"x' ; touch " INJECTION_MARKER " ; '",
		"a[$(touch " INJECTION_MARKER ")]",
	};

	for (i = 0; i < sizeof(rejected) / sizeof(rejected[0]); i++) {
		ok(validate_quoted_command_line(rejected[i], &error) == ERROR && error != NULL, "bash specific syntax is rejected: %s: %s", rejected[i], error);
		nm_free(error);
	}
	for (i = 0; i < sizeof(clean) / sizeof(clean[0]); i++) {
		ok(validate_quoted_command_line(clean[i], &error) == OK && error == NULL, "no error: %s (%s)", clean[i], error ? error : "");
		nm_free(error);
	}

	/* defense in depth: at runtime the value is not inserted after $'...', $[ or in arithmetic */
	mac->argv[0] = "x; touch " INJECTION_MARKER;
	RUN_MACRO_TEST("/bin/echo $$'\\'' $ARG1$ \\'", "/bin/echo $'\\''  \\'", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("/bin/echo \"$$[ $ARG1$ ]\"", "/bin/echo \"$[  ]\"", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("(( $ARG1$ ))", "(( '' ))", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("let x=$ARG1$", "let x=''", SHELL_QUOTE_MACRO_CHARS);
	RUN_MACRO_TEST("arr[$ARG1$]=1", "arr['']=1", SHELL_QUOTE_MACRO_CHARS);
	/* inside double quotes $' is no ANSI-C quoting, the value is inserted */
	RUN_MACRO_TEST("/bin/echo \"$$'x'\" $ARG1$", "/bin/echo \"$'x'\" 'x; touch " INJECTION_MARKER "'", SHELL_QUOTE_MACRO_CHARS);
	mac->argv[0] = NULL;

	if (!have_bash()) {
		ok(1, "skipping bash injection tests, " BASH_PATH " not found");
		return;
	}
	unlink(INJECTION_MARKER);
	for (i = 0; i < sizeof(rejected) / sizeof(rejected[0]); i++) {
		for (j = 0; j < sizeof(values) / sizeof(values[0]); j++) {
			char *expanded = NULL, *ignored;
			mac->argv[0] = (char *)values[j];
			process_macros_r(mac, (char *)rejected[i], &expanded, SHELL_QUOTE_MACRO_CHARS);
			ignored = run_bash(expanded);
			free(ignored);
			ok(access(INJECTION_MARKER, F_OK) != 0, "bash: no injection via %s with '%s' -> %s", rejected[i], values[j], expanded);
			unlink(INJECTION_MARKER);
			nm_free(expanded);
		}
	}
	mac->argv[0] = NULL;
}

/*****************************************************************************/
/*                             Main function                                 */
/*****************************************************************************/

int main(void)
{
	nagios_macros *mac;

	plan_no_plan();

	reset_variables();
	init_environment();

	mac = setup_macro_object();

	test_escaping(mac);
	test_ondemand_macros(mac);
	test_shell_quoting(mac);
	test_bash_specifics(mac);

	free(mac);

	return exit_status();
}
