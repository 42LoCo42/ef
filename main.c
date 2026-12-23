#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>

#include "ef.c"

int main(int argc, char** argv) {
	char buf[] = {
#embed "flake.nix"
		, 0
	};

	int pfd = -1;

	ef_auto_list_free ef_list_new(char, str);

	ef_cmd_async_new(async);

	ef_cmd_new(rev, "rev");
	ef_cmd_run(
		rev,
		/* .async = &async, */
		ef_cmd_io(
			ef_cmd_io_data_send(buf, 0, int tmp);
			ef_cmd_io_dup2(tmp, STDIN_FILENO, true);

			ef_cmd_io_pipe_recv(pfd, tmp);
			ef_cmd_io_dup2(tmp, STDOUT_FILENO, true);
		),
	);

	ef_cmd_new(sha, "sha256sum");
	ef_cmd_run(
		sha,
		/* .async = &async, */
		ef_cmd_io(
			ef_cmd_io_dup2(pfd, STDIN_FILENO, true);

			ef_cmd_io_data_recv(str, int tmp);
			ef_cmd_io_dup2(tmp, STDOUT_FILENO, true);
		)
	);

	ef_cmd_wait(async);
	if(ef_list_len(str) > 0) {
		printf("%.*s", (int) ef_list_len(str), str);
	} else {
		ef_diex("no data!");
	}

	/* for(size_t i = 0; i <= 2; i++) { */
	/* 	char delay[16]; */
	/* 	snprintf(delay, sizeof(delay), ) */
	/* } */

	return 0;

	ef_flag_bool(bval, false, "example bool flag", 'b', "bool");
	ef_flag_int(ival, -42, "example int flag", 0, "int", "integer");
	ef_flag_uint(uval, 1337, "example uint flag", 'u');
	ef_flag_float(fval, 6.7, "example float flag", 0, "float");
	ef_flag_string(sval, "abraxas", "example string flag", 's', "string");
	ef_flag_action(action, "example action", 'a', "action");

	ef_flag_command(
		cmd, "example subcommand", "cmd",
		ef_flag_int(subi, 10, "subcommand int", 0, "subi");
		ef_flag_command(
			xyzzy, "xyzzy", "xyzzy",
		);
	);

	ef_flag_rest("FILE");

	ef_flag_parse();

	ef_info("bval %B", bval);
	ef_info("ival %ld", ival);
	ef_info("uval %lu", uval);
	ef_info("fval %f", fval);
	ef_info("sval %s", sval);
	ef_info("action %B", action);

	ef_info("cmd %B", cmd.run);
	if(cmd.run) {
		ef_info("xyzzy %B", xyzzy.run);
		ef_info("subi %ld", subi);
	}

	ef_list_for(ef_flag_rest_list) {
		ef_info("rest[%zu] = [%s]", i, ef_flag_rest_list[i]);
	}
}
