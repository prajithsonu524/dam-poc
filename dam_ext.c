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

PG_MODULE_MAGIC;

static ProcessUtility_hook_type prev_ProcessUtility = NULL;
static ExecutorStart_hook_type prev_ExecutorStart = NULL;
void _PG_init(void);
void _PG_fini(void);
static void safe_ProcessUtility(PlannedStmt *pstmt,
                                const char *queryString,
                                bool topLevel,
                                ProcessUtilityContext context,
                                ParamListInfo params,
                                QueryEnvironment *queryEnv,
                                DestReceiver *dest,
                                QueryCompletion *qc);
static void safe_ExecutorStart(QueryDesc *queryDesc, int eflags);

#define LOG_FILE_PATH "/psql_queries.txt"

bool isSafeUpdateQueryPattern(const char *query)
{
    if (query == NULL)
        return true; // Null query is considered safe

    while (*query && isspace((unsigned char)*query))
        query++;

    if (strncasecmp(query, "update", 6) != 0)
        return true;

    const char *where_ptr = strcasestr(query, "where");
    if (where_ptr == NULL)
        return false;

    return true;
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

    bool safe = isSafeUpdateQueryPattern(query);
    if (!safe)
    {
        fprintf(fp, "UNSAFE: %s\n", query);
        fclose(fp);
        return false;
    }

    fclose(fp);
    return true;
}

void _PG_init(void)
{
    prev_ProcessUtility = ProcessUtility_hook;
    ProcessUtility_hook = safe_ProcessUtility;

    prev_ExecutorStart = ExecutorStart_hook;
    ExecutorStart_hook = safe_ExecutorStart;

    elog(INFO, "query_logger extension loaded: logging queries to %s", LOG_FILE_PATH);
}

void _PG_fini(void)
{
    ProcessUtility_hook = prev_ProcessUtility;
    ExecutorStart_hook = prev_ExecutorStart;
}

static void safe_ProcessUtility(PlannedStmt *pstmt,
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
        else
        {
            if (prev_ProcessUtility)
                prev_ProcessUtility(pstmt, queryString, topLevel, context, params, queryEnv, dest, qc);
            else
                standard_ProcessUtility(pstmt, queryString, topLevel, context, params, queryEnv, dest, qc);
        }
    }
}

/*
 * my_ExecutorStart: our ExecutorStart hook for DML/SELECT commands.
 */
static void
safe_ExecutorStart(QueryDesc *queryDesc, int eflags)
{
    if (queryDesc && queryDesc->sourceText != NULL)
    {
        elog(WARNING, "Query in my_ExecutorStart: %s", queryDesc->sourceText);
        if (!log_query(queryDesc->sourceText))
        {
            elog(WARNING, "query_logger: query is unsafe: %s", queryDesc->sourceText);
        }
        else
        {
            if (prev_ExecutorStart)
                prev_ExecutorStart(queryDesc, eflags);
            else
                standard_ExecutorStart(queryDesc, eflags);
        }
    }
}
