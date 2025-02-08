#define _GNU_SOURCE
#include <stdio.h>
#include <dlfcn.h>
#include <time.h>
#include <regex.h>
#include <string.h>
#include <ctype.h>
#include <postgresql/libpq-fe.h>

static FILE *logfile = NULL;

// SQL Injection detection pattern
static regex_t sql_injection_pattern;

static PGresult* (*real_PQexec)(PGconn *, const char *) = NULL;
static int (*real_PQsendQuery)(PGconn *, const char *) = NULL;

__attribute__((constructor)) static void init() {
    logfile = fopen("psql_queries.txt", "a");
    if (logfile) setbuf(logfile, NULL);
}

__attribute__((destructor)) static void cleanup() {
    if (logfile) fclose(logfile);
    regfree(&sql_injection_pattern);
}

// int is_sql_injection(const char *query) {
//     return regexec(&sql_injection_pattern, query, 0, NULL, 0) == 0;
// }
char* stristr(const char *haystack, const char *needle) {
    if (!*needle) return (char*)haystack;
    for (; *haystack; haystack++) {
        const char *h = haystack;
        const char *n = needle;
        while (tolower(*h) == tolower(*n) && *n) {
            h++;
            n++;
        }
        if (!*n) return (char*)haystack;
    }
    return NULL;
}

int is_sql_injection(const char *input) {
    // SQLi patterns (case-insensitive checks)
    const char *obfuscated_patterns[] = {
        "sel*/ect", "sel/*", "*/ect", "sel*ect", 
        "s/*", "/*e", "*/select", "select/*", NULL
    };

    for(int i=0; obfuscated_patterns[i]; i++) {
        if(stristr(input, obfuscated_patterns[i])) return 1;
    }
    const char *patterns[] = {
        "'or'1'='1", "1=1", "1=2", "--", "/*", "*/", "#",
        ";drop", ";delete", ";insert", "union select", "exec(", 
        "xp_", "char(", "waitfor delay", "sleep(", "benchmark(",
        "load_file", "into outfile", "0x", "%27", "||", "&&",
        "\\x27", "\\x3d\\x3d", NULL
    };

    for(int i=0; patterns[i]; i++) {
        if(stristr(input, patterns[i])) return 1;
    }

    return 0;
}
PGresult *PQexec(PGconn *conn, const char *query) {
    if (!real_PQexec) real_PQexec = dlsym(RTLD_NEXT, "PQexec");
    
    if(is_sql_injection(query)) {
        if(logfile) {
            fprintf(logfile, "[%ld] BLOCKED: %s\n", time(NULL), query);
        }
        return PQmakeEmptyPGresult(conn, PGRES_FATAL_ERROR);
    }
    
    return real_PQexec(conn, query);
}

int PQsendQuery(PGconn *conn, const char *query) {
    if (!real_PQsendQuery) real_PQsendQuery = dlsym(RTLD_NEXT, "PQsendQuery");
    
    if(is_sql_injection(query)) {
        if(logfile) {
            fprintf(logfile, "[%ld] BLOCKED: %s\n", time(NULL), query);
        }
        return 0;
    }
    
    return real_PQsendQuery(conn, query);
}
