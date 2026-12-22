/* Shared long-option, --help, and --version handling.
 * This file calls the real libc getopt, so it disables the cu.h macro. */
#define CU_NO_GETOPT_MACRO 1
#include "cu.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CU_VERSION "1.0"

struct long_def {
    const char *prog;
    const char *name;
    int has_arg;
    char val;
};

static const struct long_def long_opts[] = {
    /* basename, dirname */
    { "basename", "multiple", 0, 'a' },
    { "basename", "suffix", 1, 's' },
    { "basename", "zero", 0, 'z' },
    { "dirname", "zero", 0, 'z' },
    /* env */
    { "env", "ignore-environment", 0, 'i' },
    { "env", "null", 0, '0' },
    { "env", "unset", 1, 'u' },
    { "env", "chdir", 1, 'C' },
    { "env", "split-string", 1, 'S' },
    { "env", "argv0", 1, 'a' },
    /* cmp */
    { "cmp", "verbose", 0, 'l' },
    { "cmp", "quiet", 0, 's' },
    { "cmp", "silent", 0, 's' },
    /* mkdir */
    { "mkdir", "mode", 1, 'm' },
    { "mkdir", "parents", 0, 'p' },
    /* chmod */
    { "chmod", "recursive", 0, 'R' },
    /* chown, chgrp */
    { "chown", "recursive", 0, 'R' },
    { "chown", "no-dereference", 0, 'h' },
    { "chown", "dereference", 0, 'L' },
    { "chown", "dereference-command-line", 0, 'H' },
    { "chgrp", "recursive", 0, 'R' },
    { "chgrp", "no-dereference", 0, 'h' },
    { "chgrp", "dereference", 0, 'L' },
    { "chgrp", "dereference-command-line", 0, 'H' },
    /* cd / pwd */
    { "pwd", "logical", 0, 'L' },
    { "pwd", "physical", 0, 'P' },
    /* date */
    { "date", "utc", 0, 'u' },
    { "date", "universal", 0, 'u' },
    { "date", "date", 1, 'd' },
    { "date", "iso-8601", 2, 'I' },
    { "date", "rfc-3339", 1, 'J' },
    { "date", "rfc-email", 0, 'R' },
    /* realpath */
    { "realpath", "canonicalize-existing", 0, 'e' },
    /* readlink */
    { "readlink", "no-newline", 0, 'n' },
    /* cp */
    { "cp", "force", 0, 'f' },
    { "cp", "interactive", 0, 'i' },
    { "cp", "dereference", 0, 'L' },
    { "cp", "no-dereference", 0, 'P' },
    { "cp", "dereference-command-line", 0, 'H' },
    { "cp", "preserve", 0, 'p' },
    { "cp", "recursive", 0, 'R' },
    { "cp", "parents", 0, 'X' },
    { "cp", "archive", 0, 'a' },
    { "cp", "backup", 2, 'b' },
    { "cp", "link", 0, 'l' },
    { "cp", "no-clobber", 0, 'n' },
    { "cp", "no-target-directory", 0, 'T' },
    { "cp", "one-file-system", 0, 'x' },
    { "cp", "reflink", 2, 'K' },
    { "cp", "sparse", 2, 'M' },
    { "cp", "suffix", 1, 'S' },
    { "cp", "symbolic-link", 0, 's' },
    { "cp", "target-directory", 1, 't' },
    { "cp", "update", 0, 'u' },
    { "cp", "verbose", 0, 'v' },
    /* mv */
    { "mv", "force", 0, 'f' },
    { "mv", "interactive", 0, 'i' },
    /* rm, rmdir */
    { "rm", "force", 0, 'f' },
    { "rm", "interactive", 0, 'i' },
    { "rm", "recursive", 0, 'R' },
    { "rm", "dir", 0, 'd' },
    { "rm", "verbose", 0, 'v' },
    { "rmdir", "parents", 0, 'p' },
    { "rmdir", "verbose", 0, 'v' },
    /* ln */
    { "ln", "force", 0, 'f' },
    { "ln", "interactive", 0, 'i' },
    { "ln", "symbolic", 0, 's' },
    { "ln", "logical", 0, 'L' },
    { "ln", "physical", 0, 'P' },
    /* mkfifo, mknod */
    { "mkfifo", "mode", 1, 'm' },
    { "mknod", "mode", 1, 'm' },
    /* touch */
    { "touch", "no-create", 0, 'c' },
    { "touch", "date", 1, 'd' },
    { "touch", "reference", 1, 'r' },
    { "touch", "no-dereference", 0, 'h' },
    /* chmod / install / others */
    { "install", "directory", 0, 'd' },
    { "install", "mode", 1, 'm' },
    { "install", "owner", 1, 'o' },
    { "install", "group", 1, 'g' },
    { "install", "strip", 0, 's' },
    { "install", "preserve-timestamps", 0, 'p' },
    { "install", "target-directory", 1, 't' },
    { "install", "verbose", 0, 'v' },
    { "install", "compare", 0, 'C' },
    /* text tools */
    { "cat", "unbuffered", 0, 'u' },
    { "cat", "number", 0, 'n' },
    { "cat", "number-nonblank", 0, 'b' },
    { "cat", "squeeze-blank", 0, 's' },
    { "cat", "show-all", 0, 'A' },
    { "cat", "show-ends", 0, 'E' },
    { "cat", "show-tabs", 0, 'T' },
    { "cat", "show-nonprinting", 0, 'v' },
    { "wc", "bytes", 0, 'c' },
    { "wc", "chars", 0, 'm' },
    { "wc", "lines", 0, 'l' },
    { "wc", "words", 0, 'w' },
    { "comm", "zero-terminated", 0, 'z' },
    { "head", "bytes", 1, 'c' },
    { "head", "lines", 1, 'n' },
    { "head", "quiet", 0, 'q' },
    { "head", "silent", 0, 'q' },
    { "head", "verbose", 0, 'v' },
    { "head", "zero-terminated", 0, 'z' },
    { "tail", "bytes", 1, 'c' },
    { "tail", "lines", 1, 'n' },
    { "tail", "follow", 0, 'f' },
    { "tail", "pid", 1, 'P' },
    { "tail", "quiet", 0, 'q' },
    { "tail", "retry", 0, 'R' },
    { "tail", "silent", 0, 'q' },
    { "tail", "sleep-interval", 1, 's' },
    { "tail", "verbose", 0, 'v' },
    { "tail", "zero-terminated", 0, 'z' },
    { "sort", "ignore-leading-blanks", 0, 'b' },
    { "sort", "check", 0, 'c' },
    { "sort", "dictionary-order", 0, 'd' },
    { "sort", "ignore-case", 0, 'f' },
    { "sort", "ignore-nonprinting", 0, 'i' },
    { "sort", "key", 1, 'k' },
    { "sort", "merge", 0, 'm' },
    { "sort", "numeric-sort", 0, 'n' },
    { "sort", "output", 1, 'o' },
    { "sort", "reverse", 0, 'r' },
    { "sort", "field-separator", 1, 't' },
    { "sort", "unique", 0, 'u' },
    { "sort", "version-sort", 0, 'V' },
    { "sort", "buffer-size", 1, 'S' },
    { "sort", "debug", 0, 'D' },
    { "sort", "files0-from", 1, 'F' },
    { "sort", "general-numeric-sort", 0, 'g' },
    { "sort", "human-numeric-sort", 0, 'h' },
    { "sort", "month-sort", 0, 'M' },
    { "sort", "random-sort", 0, 'R' },
    { "sort", "stable", 0, 's' },
    { "sort", "temporary-directory", 1, 'T' },
    { "sort", "zero-terminated", 0, 'z' },
    { "cut", "bytes", 1, 'b' },
    { "cut", "characters", 1, 'c' },
    { "cut", "delimiter", 1, 'd' },
    { "cut", "fields", 1, 'f' },
    { "cut", "only-delimited", 0, 's' },
    { "cut", "complement", 0, 'C' },
    { "cut", "output-delimiter", 1, 'O' },
    { "cut", "zero-terminated", 0, 'z' },
    { "tr", "complement", 0, 'c' },
    { "tr", "delete", 0, 'd' },
    { "tr", "squeeze-repeats", 0, 's' },
    { "tr", "truncate-set1", 0, 't' },
    { "uniq", "count", 0, 'c' },
    { "uniq", "repeated", 0, 'd' },
    { "uniq", "all-repeated", 2, 'D' },
    { "uniq", "unique", 0, 'u' },
    { "uniq", "ignore-case", 0, 'i' },
    { "uniq", "skip-fields", 1, 'f' },
    { "uniq", "skip-chars", 1, 's' },
    { "uniq", "check-chars", 1, 'w' },
    { "uniq", "zero-terminated", 0, 'z' },
    { "fold", "bytes", 0, 'b' },
    { "fold", "characters", 0, 'b' },
    { "fold", "spaces", 0, 's' },
    { "fold", "width", 1, 'w' },
    { "expand", "tabs", 1, 't' },
    { "expand", "initial", 0, 'i' },
    { "unexpand", "all", 0, 'a' },
    { "unexpand", "tabs", 1, 't' },
    { "nl", "no-renumber", 0, 'p' },
    { "nl", "body-numbering", 1, 'b' },
    { "nl", "section-delimiter", 1, 'd' },
    { "nl", "footer-numbering", 1, 'f' },
    { "nl", "header-numbering", 1, 'h' },
    { "nl", "line-increment", 1, 'i' },
    { "nl", "join-blank-lines", 1, 'l' },
    { "nl", "number-format", 1, 'n' },
    { "nl", "number-separator", 1, 's' },
    { "nl", "starting-line-number", 1, 'v' },
    { "nl", "number-width", 1, 'w' },
    { "od", "address-radix", 1, 'A' },
    { "od", "skip-bytes", 1, 'j' },
    { "od", "read-bytes", 1, 'N' },
    { "od", "format", 1, 't' },
    { "od", "width", 1, 'w' },
    { "od", "output-duplicates", 0, 'v' },
    { "paste", "delimiters", 1, 'd' },
    { "paste", "serial", 0, 's' },
    { "paste", "zero-terminated", 0, 'z' },
    { "split", "suffix-length", 1, 'a' },
    { "split", "bytes", 1, 'b' },
    { "split", "lines", 1, 'l' },
    { "split", "number", 1, 'n' },
    { "fmt", "width", 1, 'w' },
    { "fmt", "goal", 1, 'g' },
    { "fmt", "split-only", 0, 's' },
    { "fmt", "uniform-spacing", 0, 'u' },
    { "fmt", "prefix", 1, 'p' },
    { "fmt", "crown-margin", 0, 'c' },
    { "fmt", "tagged-paragraph", 0, 't' },
    { "truncate", "size", 1, 's' },
    { "truncate", "no-create", 0, 'c' },
    { "truncate", "io-blocks", 0, 'o' },
    { "truncate", "reference", 1, 'r' },
    { "seq", "format", 1, 'f' },
    { "seq", "separator", 1, 's' },
    { "seq", "equal-width", 0, 'w' },
    { "sum", "sysv", 0, 's' },
    { "sum", "bsd", 0, 'r' },
    { "tee", "append", 0, 'a' },
    { "tee", "ignore-interrupts", 0, 'i' },
    /* disk and system */
    { "ls", "all", 0, 'a' },
    { "ls", "almost-all", 0, 'A' },
    { "ls", "one", 0, '1' },
    { "ls", "long", 0, 'l' },
    { "ls", "directory", 0, 'd' },
    { "ls", "recursive", 0, 'R' },
    { "ls", "reverse", 0, 'r' },
    { "ls", "size", 0, 's' },
    { "ls", "inode", 0, 'i' },
    { "ls", "classify", 0, 'F' },
    { "ls", "file-type", 0, 'p' },
    { "ls", "numeric-uid-gid", 0, 'n' },
    { "ls", "no-group", 0, 'G' },
    { "ls", "hide-control-chars", 0, 'q' },
    { "ls", "color", 2, 'K' },
    { "ls", "context", 0, 'Z' },
    { "ls", "dereference", 0, 'L' },
    { "ls", "dereference-command-line", 0, 'H' },
    { "ls", "dired", 0, 'D' },
    { "ls", "escape", 0, 'b' },
    { "ls", "human-readable", 0, 'h' },
    { "ls", "ignore", 1, 'I' },
    { "ls", "ignore-backups", 0, 'B' },
    { "ls", "indicator-style", 1, 'J' },
    { "ls", "kibibytes", 0, 'k' },
    { "ls", "literal", 0, 'N' },
    { "ls", "quote-name", 0, 'Q' },
    { "ls", "sort", 1, 'Y' },
    { "ls", "tabsize", 1, 'T' },
    { "ls", "time", 1, 'M' },
    { "ls", "time-style", 1, 'E' },
    { "ls", "width", 1, 'W' },
    { "du", "all", 0, 'a' },
    { "du", "summarize", 0, 's' },
    { "du", "dereference-args", 0, 'H' },
    { "du", "dereference", 0, 'L' },
    { "du", "one-file-system", 0, 'x' },
    { "du", "apparent-size", 0, 'A' },
    { "du", "block-size", 1, 'B' },
    { "du", "bytes", 0, 'b' },
    { "du", "count-links", 0, 'l' },
    { "du", "exclude", 1, 'e' },
    { "du", "exclude-from", 1, 'X' },
    { "du", "files0-from", 1, 'F' },
    { "du", "human-readable", 0, 'h' },
    { "du", "max-depth", 1, 'd' },
    { "du", "no-dereference", 0, 'P' },
    { "du", "null", 0, '0' },
    { "du", "separate-dirs", 0, 'S' },
    { "du", "threshold", 1, 't' },
    { "du", "time", 2, 'T' },
    { "du", "time-style", 1, 'E' },
    { "du", "total", 0, 'c' },
    { "df", "kilobytes", 0, 'k' },
    { "df", "portability", 0, 'P' },
    { "df", "total", 0, 't' },
    { "df", "all", 0, 'a' },
    { "df", "block-size", 1, 'B' },
    { "df", "exclude-type", 1, 'x' },
    { "df", "human-readable", 0, 'h' },
    { "df", "inodes", 0, 'i' },
    { "df", "local", 0, 'l' },
    { "df", "print-type", 0, 'T' },
    { "df", "si", 0, 'H' },
    { "df", "type", 1, 't' },
    { "who", "all", 0, 'a' },
    { "who", "boot", 0, 'b' },
    { "who", "dead", 0, 'd' },
    { "who", "heading", 0, 'H' },
    { "who", "login", 0, 'l' },
    { "who", "process", 0, 'p' },
    { "who", "count", 0, 'q' },
    { "who", "runlevel", 0, 'r' },
    { "who", "short", 0, 's' },
    { "who", "time", 0, 't' },
    { "who", "users", 0, 'u' },
    { "who", "mesg", 0, 'T' },
    { "who", "message", 0, 'T' },
    { "who", "writable", 0, 'T' },
    { "id", "groups", 0, 'G' },
    { "id", "group", 0, 'g' },
    { "id", "name", 0, 'n' },
    { "id", "real", 0, 'r' },
    { "id", "user", 0, 'u' },
    { "id", "context", 0, 'Z' },
    { "id", "zero", 0, 'z' },
    { "uname", "all", 0, 'a' },
    { "uname", "machine", 0, 'm' },
    { "uname", "nodename", 0, 'n' },
    { "uname", "kernel-name", 0, 's' },
    { "uname", "kernel-release", 0, 'r' },
    { "uname", "kernel-version", 0, 'v' },
    { "uname", "processor", 0, 'p' },
    { "uname", "hardware-platform", 0, 'i' },
    { "uname", "operating-system", 0, 'o' },
    { "hostname", "short", 0, 's' },
    { "hostname", "domain", 0, 'd' },
    { "hostname", "fqdn", 0, 'f' },
    { "hostname", "long", 0, 'f' },
    { "hostname", "ip-address", 0, 'i' },
    { "hostname", "all-ip-addresses", 0, 'I' },
    { "hostname", "file", 1, 'F' },
    { "printenv", "null", 0, '0' },
    { "stat", "format", 1, 'c' },
    { "stat", "printf", 1, 'c' },
    { "stat", "file-system", 0, 'f' },
    { "stat", "dereference", 0, 'L' },
    { "stat", "terse", 0, 't' },
    { "stat", "cached", 1, 'K' },
    /* pr */
    { "pr", "across", 0, 'a' },
    { "pr", "columns", 1, 'C' },
    { "pr", "date-format", 1, 'D' },
    { "pr", "double-space", 0, 'd' },
    { "pr", "expand-tabs", 2, 'e' },
    { "pr", "first-line-number", 1, 'N' },
    { "pr", "form-feed", 0, 'F' },
    { "pr", "header", 1, 'h' },
    { "pr", "indent", 1, 'o' },
    { "pr", "join-lines", 0, 'J' },
    { "pr", "length", 1, 'l' },
    { "pr", "merge", 0, 'm' },
    { "pr", "no-file-warnings", 0, 'r' },
    { "pr", "number-lines", 2, 'n' },
    { "pr", "omit-header", 0, 't' },
    { "pr", "omit-pagination", 0, 'T' },
    { "pr", "output-tabs", 2, 'i' },
    { "pr", "pages", 1, 'P' },
    { "pr", "page-width", 1, 'W' },
    { "pr", "separator", 2, 's' },
    { "pr", "sep-string", 2, 'S' },
    { "pr", "show-control-chars", 0, 'c' },
    { "pr", "show-nonprinting", 0, 'v' },
    { "pr", "width", 1, 'w' },
    /* kill */
    { "kill", "all", 0, 'a' },
    { "kill", "list", 2, 'l' },
    { "kill", "pid", 0, 'p' },
    { "kill", "queue", 1, 'q' },
    { "kill", "require-handler", 0, 'r' },
    { "kill", "show-process-state", 1, 'd' },
    { "kill", "signal", 1, 's' },
    { "kill", "table", 0, 'L' },
    { "kill", "timeout", 1, 'T' },
    { "kill", "verbose", 0, 'v' },
    /* cksum */
    { "cksum", "algorithm", 1, 'a' },
    { "cksum", "check", 0, 'c' },
    { "cksum", "length", 1, 'l' },
    { "cksum", "warn", 0, 'w' },
    { "cksum", "zero", 0, 'z' },
    { "timeout", "foreground", 0, 'f' },
    { "timeout", "kill-after", 1, 'k' },
    { "timeout", "preserve-status", 0, 'p' },
    { "timeout", "signal", 1, 's' },
    { "csplit", "keep-files", 0, 'k' },
    { "csplit", "quiet", 0, 's' },
    { "csplit", "silent", 0, 's' },
    { "csplit", "prefix", 1, 'f' },
    { "csplit", "digits", 1, 'n' },
    { "nice", "adjustment", 1, 'n' },
    { "pathchk", "portability", 0, 'p' },
    { "tty", "silent", 0, 's' },
    { "tty", "quiet", 0, 's' },
    { "tac", "before", 0, 'b' },
    { "tac", "regex", 0, 'r' },
    { "tac", "separator", 1, 's' },
    { "base64", "decode", 0, 'd' },
    { "base64", "ignore-garbage", 0, 'i' },
    { "base64", "wrap", 1, 'w' },
    { "base32", "decode", 0, 'd' },
    { "base32", "ignore-garbage", 0, 'i' },
    { "base32", "wrap", 1, 'w' },
    { "factor", "exponents", 0, 'h' },
    { "shuf", "echo", 0, 'e' },
    { "shuf", "input-range", 1, 'i' },
    { "shuf", "head-count", 1, 'n' },
    { "shuf", "output", 1, 'o' },
    { "shuf", "random-source", 1, 'R' },
    { "shuf", "repeat", 0, 'r' },
    { "shuf", "zero-terminated", 0, 'z' },
    { "b2sum", "binary", 0, 'b' },
    { "b2sum", "check", 0, 'c' },
    { "b2sum", "length", 1, 'l' },
    { "b2sum", "tag", 0, 'T' },
    { "b2sum", "text", 0, 't' },
    { "b2sum", "zero", 0, 'z' },
    { "b2sum", "ignore-missing", 0, 'M' },
    { "b2sum", "quiet", 0, 'Q' },
    { "b2sum", "status", 0, 'S' },
    { "b2sum", "strict", 0, 'X' },
    { "b2sum", "warn", 0, 'W' },
    /* md5sum and sha*sum */
    { "md5sum", "binary", 0, 'b' }, { "md5sum", "check", 0, 'c' },
    { "md5sum", "tag", 0, 'T' }, { "md5sum", "text", 0, 't' },
    { "md5sum", "zero", 0, 'z' }, { "md5sum", "ignore-missing", 0, 'M' },
    { "md5sum", "quiet", 0, 'Q' }, { "md5sum", "status", 0, 'S' },
    { "md5sum", "strict", 0, 'X' }, { "md5sum", "warn", 0, 'W' },
    { "sha1sum", "binary", 0, 'b' }, { "sha1sum", "check", 0, 'c' },
    { "sha1sum", "tag", 0, 'T' }, { "sha1sum", "text", 0, 't' },
    { "sha1sum", "zero", 0, 'z' }, { "sha1sum", "ignore-missing", 0, 'M' },
    { "sha1sum", "quiet", 0, 'Q' }, { "sha1sum", "status", 0, 'S' },
    { "sha1sum", "strict", 0, 'X' }, { "sha1sum", "warn", 0, 'W' },
    { "sha224sum", "binary", 0, 'b' }, { "sha224sum", "check", 0, 'c' },
    { "sha224sum", "tag", 0, 'T' }, { "sha224sum", "text", 0, 't' },
    { "sha224sum", "zero", 0, 'z' }, { "sha224sum", "ignore-missing", 0, 'M' },
    { "sha224sum", "quiet", 0, 'Q' }, { "sha224sum", "status", 0, 'S' },
    { "sha224sum", "strict", 0, 'X' }, { "sha224sum", "warn", 0, 'W' },
    { "sha256sum", "binary", 0, 'b' }, { "sha256sum", "check", 0, 'c' },
    { "sha256sum", "tag", 0, 'T' }, { "sha256sum", "text", 0, 't' },
    { "sha256sum", "zero", 0, 'z' }, { "sha256sum", "ignore-missing", 0, 'M' },
    { "sha256sum", "quiet", 0, 'Q' }, { "sha256sum", "status", 0, 'S' },
    { "sha256sum", "strict", 0, 'X' }, { "sha256sum", "warn", 0, 'W' },
    { "sha384sum", "binary", 0, 'b' }, { "sha384sum", "check", 0, 'c' },
    { "sha384sum", "tag", 0, 'T' }, { "sha384sum", "text", 0, 't' },
    { "sha384sum", "zero", 0, 'z' }, { "sha384sum", "ignore-missing", 0, 'M' },
    { "sha384sum", "quiet", 0, 'Q' }, { "sha384sum", "status", 0, 'S' },
    { "sha384sum", "strict", 0, 'X' }, { "sha384sum", "warn", 0, 'W' },
    { "sha512sum", "binary", 0, 'b' }, { "sha512sum", "check", 0, 'c' },
    { "sha512sum", "tag", 0, 'T' }, { "sha512sum", "text", 0, 't' },
    { "sha512sum", "zero", 0, 'z' }, { "sha512sum", "ignore-missing", 0, 'M' },
    { "sha512sum", "quiet", 0, 'Q' }, { "sha512sum", "status", 0, 'S' },
    { "sha512sum", "strict", 0, 'X' }, { "sha512sum", "warn", 0, 'W' },
    { "shred", "force", 0, 'f' },
    { "shred", "iterations", 1, 'n' },
    { "shred", "random-source", 1, 'R' },
    { "shred", "size", 1, 's' },
    { "shred", "remove", 0, 'u' },
    { "shred", "verbose", 0, 'v' },
    { "shred", "exact", 0, 'x' },
    { "shred", "zero", 0, 'z' },
    { "pinky", "lookup", 0, 'D' },
    { "basenc", "base64", 0, '1' },
    { "basenc", "base64url", 0, '2' },
    { "basenc", "base58", 0, '3' },
    { "basenc", "base32", 0, '4' },
    { "basenc", "base32hex", 0, '5' },
    { "basenc", "base16", 0, '6' },
    { "basenc", "base2msbf", 0, '7' },
    { "basenc", "base2lsbf", 0, '8' },
    { "basenc", "decode", 0, 'd' },
    { "basenc", "ignore-garbage", 0, 'i' },
    { "basenc", "wrap", 1, 'w' },
    { "basenc", "z85", 0, '9' },
    { "chcon", "dereference", 0, 'D' },
    { "chcon", "no-dereference", 0, 'h' },
    { "chcon", "user", 1, 'u' },
    { "chcon", "role", 1, 'r' },
    { "chcon", "type", 1, 't' },
    { "chcon", "range", 1, 'l' },
    { "chcon", "reference", 1, 'F' },
    { "chcon", "recursive", 0, 'R' },
    { "chcon", "verbose", 0, 'v' },
    { "chcon", "preserve-root", 0, 'S' },
    { "chcon", "no-preserve-root", 0, 'N' },
    { "runcon", "compute", 0, 'c' },
    { "runcon", "user", 1, 'u' },
    { "runcon", "role", 1, 'r' },
    { "runcon", "type", 1, 't' },
    { "runcon", "range", 1, 'l' },
    { "numfmt", "debug", 0, 'D' },
    { "numfmt", "delimiter", 1, 'd' },
    { "numfmt", "field", 1, 'F' },
    { "numfmt", "format", 1, 'G' },
    { "numfmt", "from", 1, 'J' },
    { "numfmt", "from-unit", 1, 'K' },
    { "numfmt", "grouping", 0, 'g' },
    { "numfmt", "header", 0, 'H' },
    { "numfmt", "invalid", 1, 'I' },
    { "numfmt", "padding", 1, 'P' },
    { "numfmt", "round", 1, 'R' },
    { "numfmt", "suffix", 1, 'S' },
    { "numfmt", "to", 1, 'T' },
    { "numfmt", "to-unit", 1, 'U' },
    { "numfmt", "unit-separator", 1, 'V' },
    { "numfmt", "zero-terminated", 0, 'z' },
    { "dircolors", "sh", 0, 'b' },
    { "dircolors", "bourne-shell", 0, 'b' },
    { "dircolors", "csh", 0, 'c' },
    { "dircolors", "c-shell", 0, 'c' },
    { "dircolors", "print-database", 0, 'p' },
    { "dircolors", "print-ls-colors", 0, 'L' },
    { "ptx", "auto-reference", 0, 'A' },
    { "ptx", "traditional", 0, 'G' },
    { "ptx", "flag-truncation", 1, 'F' },
    { "ptx", "macro-name", 1, 'M' },
    { "ptx", "format", 1, 'O' },
    { "ptx", "right-side-refs", 0, 'R' },
    { "ptx", "sentence-regexp", 1, 'S' },
    { "ptx", "word-regexp", 1, 'W' },
    { "ptx", "break-file", 1, 'b' },
    { "ptx", "ignore-case", 0, 'f' },
    { "ptx", "gap-size", 1, 'g' },
    { "ptx", "ignore-file", 1, 'i' },
    { "ptx", "only-file", 1, 'o' },
    { "ptx", "references", 0, 'r' },
    { "ptx", "typeset-mode", 0, 't' },
    { "ptx", "width", 1, 'w' },
    /* cmp, wc, readlink, realpath, hostname */
    { "cmp", "bytes", 1, 'n' },
    { "cmp", "ignore-initial", 1, 'i' },
    { "cmp", "print-bytes", 0, 'b' },
    { "wc", "max-line-length", 0, 'L' },
    { "wc", "files0-from", 1, 'F' },
    { "wc", "total", 2, 'T' },
    { "readlink", "canonicalize", 0, 'f' },
    { "readlink", "canonicalize-existing", 0, 'e' },
    { "readlink", "canonicalize-missing", 0, 'm' },
    { "readlink", "no-newline", 0, 'n' },
    { "readlink", "quiet", 0, 'q' },
    { "readlink", "silent", 0, 's' },
    { "readlink", "verbose", 0, 'v' },
    { "readlink", "zero", 0, 'z' },
    { "realpath", "canonicalize", 0, 'E' },
    { "realpath", "canonicalize-existing", 0, 'e' },
    { "realpath", "canonicalize-missing", 0, 'm' },
    { "realpath", "logical", 0, 'L' },
    { "realpath", "no-symlinks", 0, 's' },
    { "realpath", "physical", 0, 'P' },
    { "realpath", "quiet", 0, 'q' },
    { "realpath", "relative-base", 1, 'B' },
    { "realpath", "relative-to", 1, 'R' },
    { "realpath", "strip", 0, 's' },
    { "realpath", "zero", 0, 'z' },
    { "hostname", "alias", 0, 'a' },
    { "hostname", "all-fqdns", 0, 'A' },
    { "hostname", "boot", 0, 'b' },
    { "hostname", "nis", 0, 'y' },
    { "hostname", "yp", 0, 'y' },
    /* sync, mktemp, stdbuf, stty */
    /* mkdir, join, csplit, split, date additions */
    { "mkdir", "verbose", 0, 'v' },
    { "join", "ignore-case", 0, 'i' },
    { "join", "zero-terminated", 0, 'z' },
    { "csplit", "suffix-format", 1, 'b' },
    { "csplit", "elide-empty-files", 0, 'z' },
    { "split", "elide-empty-files", 0, 'e' },
    { "split", "unbuffered", 0, 'u' },
    { "split", "line-bytes", 1, 'C' },
    { "split", "separator", 1, 't' },
    { "date", "file", 1, 'f' },
    { "date", "reference", 1, 'r' },
    { "date", "resolution", 0, 'N' },
    { "date", "set", 1, 's' },
    /* chgrp, chmod, chown, ln, mv, install, tee, timeout, env, mkdir, od */
    { "chmod", "changes", 0, 'c' },
    { "chmod", "no-dereference", 0, 'h' },
    { "chmod", "quiet", 0, 'f' },
    { "chmod", "reference", 1, 'r' },
    { "chmod", "silent", 0, 'f' },
    { "chmod", "verbose", 0, 'v' },
    { "chown", "changes", 0, 'c' },
    { "chown", "quiet", 0, 'f' },
    { "chown", "reference", 1, 'r' },
    { "chown", "silent", 0, 'f' },
    { "chown", "verbose", 0, 'v' },
    { "chgrp", "changes", 0, 'c' },
    { "chgrp", "quiet", 0, 'f' },
    { "chgrp", "reference", 1, 'r' },
    { "chgrp", "silent", 0, 'f' },
    { "chgrp", "verbose", 0, 'v' },
    { "ln", "backup", 0, 'b' },
    { "ln", "directory", 0, 'F' },
    { "ln", "no-dereference", 0, 'n' },
    { "ln", "no-target-directory", 0, 'T' },
    { "ln", "relative", 0, 'r' },
    { "ln", "suffix", 1, 'S' },
    { "ln", "target-directory", 1, 't' },
    { "ln", "verbose", 0, 'v' },
    { "mv", "backup", 0, 'b' },
    { "mv", "context", 2, 'Z' },
    { "mv", "no-clobber", 0, 'n' },
    { "mv", "no-target-directory", 0, 'T' },
    { "mv", "suffix", 1, 'S' },
    { "mv", "target-directory", 1, 't' },
    { "mv", "update", 0, 'u' },
    { "mv", "verbose", 0, 'v' },
    { "install", "backup", 0, 'b' },
    { "install", "no-target-directory", 0, 'T' },
    { "install", "suffix", 1, 'S' },
    { "tee", "output-error", 2, 'O' },
    { "timeout", "verbose", 0, 'v' },
    { "env", "debug", 0, 'D' },
    { "mkdir", "context", 2, 'Z' },
    { "od", "traditional", 0, 'T' },
    { "od", "strings", 2, 'Q' },
    { "sync", "data", 0, 'd' },
    { "sync", "file-system", 0, 'f' },
    { "mktemp", "directory", 0, 'd' },
    { "mktemp", "dry-run", 0, 'u' },
    { "mktemp", "quiet", 0, 'q' },
    { "mktemp", "tmpdir", 1, 'p' },
    { "stdbuf", "error", 1, 'e' },
    { "stdbuf", "input", 1, 'i' },
    { "stdbuf", "output", 1, 'o' },
    { "stty", "all", 0, 'a' },
    { "stty", "file", 1, 'F' },
    { "stty", "save", 0, 'g' },
};

static int preprocessed;
static int pending_error;

#if defined(CU_PROFILE_POSIX)
/* POSIX-only profile: each utility accepts only its POSIX options. */
static const char *posix_optstring(const char *prog)
{
    static const struct {
        const char *prog;
        const char *opts;
    } table[] = {
        { "basename", "" },
        { "cat", "u" },
        { "chgrp", "hHLPR" },
        { "chmod", "R" },
        { "chown", "hHLPR" },
        { "cksum", "" },
        { "cmp", "ls" },
        { "comm", "123" },
        { "cp", "fHiLPpR" },
        { "cut", "b:c:d:f:ns" },
        { "date", "u" },
        { "df", "kPt" },
        { "dirname", "" },
        { "du", "asHkLx" },
        { "env", "+i" },
        { "expand", "t:" },
        { "fold", "bsw:" },
        { "head", "c:n:" },
        { "id", "Ggnru" },
        { "join", "a:e:o:t:v:1:2:" },
        { "ln", "fsLP" },
        { "ls", "aAcCdFgHiklLmnopqRrSsStu1x" },
        { "mkdir", "m:p" },
        { "mkfifo", "m:" },
        { "mv", "fi" },
        { "nice", "+n:" },
        { "od", "A:j:N:t:v" },
        { "paste", "d:s" },
        { "pathchk", "p" },
        { "pwd", "LP" },
        { "readlink", "n" },
        { "realpath", "Ee" },
        { "rm", "fiRr" },
        { "rmdir", "p" },
        { "sort", "bcCdfik:mno:rt:u" },
        { "split", "a:b:l:" },
        { "tail", "fn:c:r" },
        { "tee", "ai" },
        { "timeout", "+fk:ps:" },
        { "touch", "acmr:t:d:" },
        { "tr", "cCds" },
        { "tty", "s" },
        { "uname", "amnrsv" },
        { "unexpand", "at:" },
        { "uniq", "cdf:s:u" },
        { "wc", "cmlw" },
        { "who", "abdHlmpqrsTtu" },
    };
    size_t i;
    for (i = 0; i < sizeof table / sizeof table[0]; i++)
        if (strcmp(table[i].prog, prog) == 0) return table[i].opts;
    return NULL;
}
#endif

static void print_version(void)
{
    printf("%s (ufo-coreutils) %s\n", cu_prog, CU_VERSION);
    printf("Profile: %s\n", cu_profile_name());
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(1, errno, "write error");
    }
    exit(0);
}

static void print_help(void)
{
    printf("Usage: %s [OPTION]... [FILE]...\n", cu_prog);
    printf("Portable coreutils implementation (%s profile).\n", cu_profile_name());
    printf("This command supports the GNU-compatible options listed in its manual page.\n");
    if (fflush(stdout) != 0 || ferror(stdout)) {
        cu_error(1, errno, "write error");
    }
    exit(0);
}

void cu_handle_early_args(int argc, char **argv)
{
#if defined(CU_PROFILE_POSIX)
    (void)argc;
    (void)argv;
#else
    if (argc > 1) {
        if (strcmp(argv[1], "--help") == 0) print_help();
        if (strcmp(argv[1], "--version") == 0) print_version();
    }
#endif
}

static int lookup_long(const char *name, size_t len, const struct long_def **out)
{
    size_t i, found = 0;
    const struct long_def *match = NULL;
    const char *prog = cu_prog;
    if (strcmp(prog, "dir") == 0 || strcmp(prog, "vdir") == 0) prog = "ls";
    for (i = 0; i < sizeof long_opts / sizeof long_opts[0]; i++) {
        const struct long_def *d = &long_opts[i];
        if (strcmp(d->prog, prog) != 0) continue;
        if (strlen(d->name) == len && strncmp(d->name, name, len) == 0) {
            *out = d;
            return 0;
        }
        if (strncmp(d->name, name, len) == 0) {
            found++;
            match = d;
        }
    }
    if (found == 1) {
        *out = match;
        return 0;
    }
    if (found > 1) return -2;
    return -1;
}

static int short_takes_arg(const char *optstring, int c)
{
    const char *p = optstring;
    if (*p == '+' || *p == '-') p++;
    while (*p) {
        if (*p == ':' || *p == ';') { p++; continue; }
        if (*p == c) return p[1] == ':' && p[2] != ':';
        p++;
        if (p[0] == ':') p++;
    }
    return 0;
}

static void scan_short_token(const char *optstring, const char *tok, int *expect_arg)
{
    const char *p = tok + 1;
    while (*p) {
        int c = (unsigned char)*p++;
        if (c == ':') continue;
        if (short_takes_arg(optstring, c)) {
            if (*p == '\0') *expect_arg = 1;
            return;
        }
    }
}

static void preprocess_args(int argc, char **argv, const char *optstring)
{
    int i = 1, expect_arg = 0, endopts = 0;
    while (i < argc) {
        char *tok = argv[i];
        const char *name, *eq;
        size_t namelen;
        const struct long_def *def = NULL;
        int rc;

        if (expect_arg) {
            expect_arg = 0;
            i++;
            continue;
        }
        if (endopts) { i++; continue; }
        if (strcmp(tok, "--") == 0) { endopts = 1; i++; continue; }

        if (tok[0] == '-' && tok[1] == '-' && tok[2] != '\0') {
#if defined(CU_PROFILE_POSIX)
            cu_error(0, 0, "unrecognized option '%s'", tok);
            pending_error = 1;
            return;
#endif
            name = tok + 2;
            eq = strchr(name, '=');
            namelen = eq ? (size_t)(eq - name) : strlen(name);
            if ((namelen == 4 && strncmp(name, "help", 4) == 0) ||
                (namelen == 7 && strncmp(name, "version", 7) == 0)) {
                if (eq) {
                    cu_error(0, 0, "option '--%.*s' doesn't allow an argument",
                             (int)namelen, name);
                    pending_error = 1;
                    return;
                }
                if (namelen == 4) print_help();
                print_version();
            }
            rc = lookup_long(name, namelen, &def);
            if (rc == -2) {
                cu_error(0, 0, "option '--%.*s' is ambiguous", (int)namelen, name);
                pending_error = 1;
                return;
            }
            if (rc != 0) {
                cu_error(0, 0, "unrecognized option '--%.*s'", (int)namelen, name);
                pending_error = 1;
                return;
            }
            if (def->has_arg == 2) {
                char *n = cu_xmalloc(eq ? strlen(eq) + 3 : 3);
                n[0] = '-';
                n[1] = def->val;
                if (eq) strcpy(n + 2, eq + 1);
                else n[2] = '\0';
                argv[i] = n;
            } else if (def->has_arg) {
                if (eq) {
                    char *n = cu_xmalloc(strlen(def->val ? " " : "") + 1 +
                                          strlen(eq + 1) + 1);
                    if (eq[1] == '\0') {
                        cu_error(0, 0, "option '--%.*s' requires an argument",
                                 (int)namelen, name);
                        pending_error = 1;
                        free(n);
                        return;
                    }
                    n[0] = '-';
                    n[1] = def->val;
                    strcpy(n + 2, eq + 1);
                    argv[i] = n;
                } else {
                    char *n = cu_xmalloc(3);
                    n[0] = '-';
                    n[1] = def->val;
                    n[2] = '\0';
                    argv[i] = n;
                    expect_arg = 1;
                }
            } else {
                if (eq) {
                    cu_error(0, 0, "option '--%.*s' doesn't allow an argument",
                             (int)namelen, name);
                    pending_error = 1;
                    return;
                }
                {
                    char *n = cu_xmalloc(3);
                    n[0] = '-';
                    n[1] = def->val;
                    n[2] = '\0';
                    argv[i] = n;
                }
            }
            i++;
            continue;
        }
        if (tok[0] == '-' && tok[1] != '\0') {
            scan_short_token(optstring, tok, &expect_arg);
        }
        i++;
    }
}

static void permute_args(int argc, char **argv, const char *optstring)
{
    char **opts, **nonopts, **out;
    int i, no = 0, nn = 0, k = 0, saw_end = 0, endopts = 0;

    if (argc <= 2) return;
    if (strcmp(cu_profile_name(), "gnu") != 0) return;
    if (getenv("POSIXLY_CORRECT") != NULL) return;
    if (optstring && (*optstring == '+' || *optstring == '-')) return;
    opts = cu_xmalloc((size_t)argc * sizeof *opts);
    nonopts = cu_xmalloc((size_t)argc * sizeof *nonopts);
    out = cu_xmalloc((size_t)argc * sizeof *out);
    for (i = 1; i < argc; i++) {
        char *tok = argv[i];
        if (!endopts && strcmp(tok, "--") == 0) {
            endopts = 1;
            saw_end = 1;
            continue;
        }
        if (!endopts && tok[0] == '-' && tok[1] != '\0' &&
            !((tok[1] == '.' || isdigit((unsigned char)tok[1])) &&
              strchr(optstring, tok[1]) == NULL)) {
            int expect_arg = 0;
            opts[no++] = tok;
            scan_short_token(optstring, tok, &expect_arg);
            if (expect_arg && i + 1 < argc)
                opts[no++] = argv[++i];
        } else {
            nonopts[nn++] = tok;
        }
    }
    out[k++] = argv[0];
    for (i = 0; i < no; i++) out[k++] = opts[i];
    if (saw_end) out[k++] = cu_xstrdup("--");
    for (i = 0; i < nn; i++) out[k++] = nonopts[i];
    for (i = 0; i < argc; i++) argv[i] = out[i];
    free(opts);
    free(nonopts);
    free(out);
}

int cu_getopt(int argc, char **argv, const char *optstring)
{
#if defined(CU_PROFILE_POSIX)
    {
        const char *po = posix_optstring(cu_prog);
        if (po) optstring = po;
    }
#endif
    if (!preprocessed) {
        preprocessed = 1;
        preprocess_args(argc, argv, optstring);
        if (!pending_error) permute_args(argc, argv, optstring);
    }
    if (pending_error) return '?';
    return getopt(argc, argv, optstring);
}
