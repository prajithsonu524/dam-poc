#define _GNU_SOURCE
#include "postgresql/17/server/postgres.h"
#include "postgresql/17/server/fmgr.h"
#include "postgresql/17/server/tcop/utility.h"
#include "postgresql/17/server/executor/executor.h"
#include "postgresql/17/server/miscadmin.h"
#include <stdio.h>
#include <stdbool.h>
#include <postgresql/17/server/nodes/plannodes.h>
#include <postgresql/17/server/utils/queryenvironment.h>
#include <postgresql/17/server/tcop/dest.h>
#include <postgresql/17/server/nodes/params.h>
#include <postgresql/17/server/executor/execdesc.h>
#include <postgresql/17/server/tcop/cmdtag.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <pg_query.h>
#include <json-c/json.h>

/* Required macro for dynamically loaded modules */
PG_MODULE_MAGIC;

static ProcessUtility_hook_type prev_ProcessUtility = NULL;
static ExecutorStart_hook_type prev_ExecutorStart = NULL;

/* Hardcoded log file path */
#define LOG_FILE_PATH "/psql_queries.txt"

/* Function prototypes */
void _PG_init(void);
void _PG_fini(void);
static void my_ProcessUtility(PlannedStmt *pstmt,
                              const char *queryString,
                              bool topLevel,
                              ProcessUtilityContext context,
                              ParamListInfo params,
                              QueryEnvironment *queryEnv,
                              DestReceiver *dest,
                              QueryCompletion *qc);
static void my_ExecutorStart(QueryDesc *queryDesc, int eflags);
int isSafeUpdateQuery(const char *query);

// int isSafeUpdateQuery(const char *query)
// {
//     if (query == NULL)
//         return 1;

//     /* Make a copy of the query to ensure it's safe to pass to the parser */
//     char *query_copy = strdup(query);
//     if (!query_copy)
//         return 1;

//     PgQueryParseResult result = pg_query_parse(query_copy);
//     free(query_copy);

//     if (result.error != NULL)
//     {
//         elog(WARNING, "SQL parsing failed: %s", result.error->message);
//         pg_query_free_parse_result(result);
//         return 0; /* Treat parse error as unsafe */
//     }

//     if (result.parse_tree == NULL || strlen(result.parse_tree) == 0)
//     {
//         pg_query_free_parse_result(result);
//         return 1;
//     }

//     /* Parse the returned JSON AST using json-c */
//     json_object *ast = json_tokener_parse(result.parse_tree);
//     pg_query_free_parse_result(result);
//     if (ast == NULL)
//         return 1;

//     /* Debug: print the AST to PostgreSQL log (limited to 1000 chars) */
//     const char *ast_str = json_object_to_json_string_ext(ast, JSON_C_TO_STRING_PRETTY);
//     elog(DEBUG1, "AST: %.1000s", ast_str ? ast_str : "null");

//     /* Get the "stmts" array from the AST */
//     json_object *stmts = NULL;
//     if (!json_object_object_get_ex(ast, "stmts", &stmts) ||
//         json_object_get_type(stmts) != json_type_array)
//     {
//         json_object_put(ast);
//         return 1;
//     }

//     if (json_object_array_length(stmts) == 0)
//     {
//         json_object_put(ast);
//         return 1;
//     }

//     json_object *first_stmt = json_object_array_get_idx(stmts, 0);
//     if (first_stmt == NULL)
//     {
//         json_object_put(ast);
//         return 1;
//     }

//     /* Get the "stmt" field */
//     json_object *stmt = NULL;
//     if (!json_object_object_get_ex(first_stmt, "stmt", &stmt))
//     {
//         json_object_put(ast);
//         return 1;
//     }

//     /* Check for an UPDATE statement; try "UpdateStmt" then "update_stmt" */
//     json_object *updateStmt = NULL;
//     if (!json_object_object_get_ex(stmt, "UpdateStmt", &updateStmt))
//         json_object_object_get_ex(stmt, "update_stmt", &updateStmt);
//     if (updateStmt == NULL)
//     {
//         json_object_put(ast);
//         return 1; /* Not an UPDATE; consider safe */
//     }

//     /* Look for the WHERE clause: try "whereClause" then "where_clause" */
//     json_object *whereClause = NULL;
//     if (!json_object_object_get_ex(updateStmt, "whereClause", &whereClause))
//         json_object_object_get_ex(updateStmt, "where_clause", &whereClause);
//     if (whereClause == NULL)
//     {
//         json_object_put(ast);
//         return 0; /* No WHERE clause → unsafe */
//     }

//     json_object_put(ast);
//     return 1;
// }

int isSafeUpdateQuery(const char *query)
{
    if (query == NULL)
        return 1;

    elog(WARNING, "Query in isSafeUpdateQuery copy: %s", query);

    PgQueryParseResult result = pg_query_parse(query);

    if (result.error != NULL)
    {
        elog(WARNING, "SQL parsing failed: %s", result.error->message);
        pg_query_free_parse_result(result);
        return 0; /* Treat parse error as unsafe */
    }
    printf(result.parse_tree);
    return 1;
}

bool log_query(const char *query)
{
    printf("Query in my function: %s\n", query);

    if (strcmp(query, "BEGIN") == 0 || strcmp(query, "COMMIT") == 0 || strcmp(query, "ROLLBACK") == 0)
    {
        printf("Skipping transaction query: %s\n", query);
        return true;
    }

    FILE *fp = fopen(LOG_FILE_PATH, "a");
    if (!fp)
    {
        elog(WARNING, "query_logger: could not open log file %s", LOG_FILE_PATH);
        return true;
    }

    int safe = isSafeUpdateQuery(query);
    if (!safe)
    {
        fprintf(fp, "UNSAFE: %s\n", query);
        fclose(fp);
        return false;
    }
    else
    {
        fprintf(fp, "SAFE: %s\n", query);
    }

    fclose(fp);
    return true;
}

/* _PG_init: called when the extension is loaded */
void _PG_init(void)
{
    prev_ProcessUtility = ProcessUtility_hook;
    ProcessUtility_hook = my_ProcessUtility;

    prev_ExecutorStart = ExecutorStart_hook;
    ExecutorStart_hook = my_ExecutorStart;

    elog(INFO, "query_logger extension loaded: logging queries to %s", LOG_FILE_PATH);
}

/* _PG_fini: called when the extension is unloaded (rarely used) */
void _PG_fini(void)
{
    ProcessUtility_hook = prev_ProcessUtility;
    ExecutorStart_hook = prev_ExecutorStart;
}

/*
 * my_ProcessUtility: our ProcessUtility hook for utility commands.
 * PostgreSQL 17's hook signature takes 8 parameters.
 */
static void my_ProcessUtility(PlannedStmt *pstmt,
                              const char *queryString,
                              bool topLevel,
                              ProcessUtilityContext context,
                              ParamListInfo params,
                              QueryEnvironment *queryEnv,
                              DestReceiver *dest,
                              QueryCompletion *qc)
{
    if (queryString != NULL)
    {
        elog(WARNING, "Query in my_ProcessUtility: %s", queryString);

        if (!log_query(queryString))
        {
            elog(WARNING, "query_logger: query is unsafe: %s", queryString);
        }
    }

    if (prev_ProcessUtility)
        prev_ProcessUtility(pstmt, queryString, topLevel, context, params, queryEnv, dest, qc);
    else
        standard_ProcessUtility(pstmt, queryString, topLevel, context, params, queryEnv, dest, qc);
}

/*
 * my_ExecutorStart: our ExecutorStart hook for DML/SELECT commands.
 */
static void
my_ExecutorStart(QueryDesc *queryDesc, int eflags)
{
    if (queryDesc && queryDesc->sourceText != NULL)
    {
        elog(WARNING, "Query in my_ExecutorStart: %s", queryDesc->sourceText);
        if (!log_query(queryDesc->sourceText))
        {
            elog(WARNING, "query_logger: query is unsafe: %s", queryDesc->sourceText);
        }
    }

    if (prev_ExecutorStart)
        prev_ExecutorStart(queryDesc, eflags);
    else
        standard_ExecutorStart(queryDesc, eflags);
}

// int main()
// {
//     int safe = isSafeUpdateQuery("UPDATE users SET name = 'Alice' WHERE id = 1");
//     printf("Safe: %d\n", safe);
//     return 0;
// }
