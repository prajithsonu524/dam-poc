#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <pg_query.h>
#include <json-c/json.h>

/* Helper function: remove all whitespace from a string.
   Returns a newly allocated string which must be freed. */
char *remove_whitespace(const char *input)
{
    size_t len = strlen(input);
    char *result = malloc(len + 1);
    if (!result)
        return NULL;
    size_t j = 0;
    for (size_t i = 0; i < len; i++)
    {
        if (!isspace((unsigned char)input[i]))
        {
            result[j++] = input[i];
        }
    }
    result[j] = '\0';
    return result;
}

/* isTrivialWhereClause:
   Checks if the JSON representation of the WHERE clause (as dumped by json-c)
   becomes exactly "1=1", "true", or "'1'='1'", or contains "or1=1". */
int isTrivialWhereClause(json_object *whereClause)
{
    const char *json_str = json_object_to_json_string(whereClause);
    char *no_ws = remove_whitespace(json_str);
    if (!no_ws)
    {
        return 0;
    }
    int trivial = 0;
    if (strcmp(no_ws, "1=1") == 0 ||
        strcmp(no_ws, "true") == 0 ||
        strcmp(no_ws, "'1'='1'") == 0)
    {
        trivial = 1;
    }
    else if (strstr(no_ws, "or1=1") != NULL)
    {
        trivial = 1;
    }
    free(no_ws);
    return trivial;
}

/* isSafeUpdateQuery:
   Parses a PostgreSQL UPDATE query using libpg_query, inspects the AST via json-c,
   and returns 1 (true) if the query is considered safe (i.e. it is an UPDATE that has a WHERE clause
   that is not trivial), and 0 (false) if unsafe.
*/
int isSafeUpdateQuery(const char *query)
{
    PgQueryParseResult result = pg_query_parse(query);
    if (result.error != NULL)
    {
        fprintf(stderr, "SQL parsing failed: %s\n", result.error->message);
        pg_query_free_parse_result(result);
        return 0; // Treat parse error as unsafe.
    }

    // Parse the returned JSON AST using json-c.
    json_object *ast = json_tokener_parse(result.parse_tree);
    pg_query_free_parse_result(result);
    if (!ast)
    {
        return 1; // No valid AST; assume safe.
    }

    // Expect the AST to be an object with a key "stmts" containing an array.
    json_object *stmts = NULL;
    if (!json_object_object_get_ex(ast, "stmts", &stmts) ||
        !json_object_is_type(stmts, json_type_array))
    {
        json_object_put(ast);
        return 1;
    }

    // Get the first statement.
    json_object *first_stmt = json_object_array_get_idx(stmts, 0);
    if (!first_stmt)
    {
        json_object_put(ast);
        return 1;
    }

    // Get the "stmt" field from the first statement.
    json_object *stmt = NULL;
    if (!json_object_object_get_ex(first_stmt, "stmt", &stmt))
    {
        json_object_put(ast);
        return 1;
    }

    // Check for an UPDATE statement; try "UpdateStmt" then "update_stmt".
    json_object *updateStmt = NULL;
    if (!json_object_object_get_ex(stmt, "UpdateStmt", &updateStmt))
    {
        json_object_object_get_ex(stmt, "update_stmt", &updateStmt);
    }
    if (!updateStmt)
    {
        json_object_put(ast);
        return 1; // Not an UPDATE; consider it safe.
    }

    // Debug: print updateStmt (optional)
    // printf("UpdateStmt AST:\n%s\n", json_object_to_json_string_ext(updateStmt, JSON_C_TO_STRING_PRETTY));

    // Look for the WHERE clause: try "whereClause" then "where_clause".
    json_object *whereClause = NULL;
    if (!json_object_object_get_ex(updateStmt, "whereClause", &whereClause))
    {
        json_object_object_get_ex(updateStmt, "where_clause", &whereClause);
    }
    if (!whereClause)
    {
        json_object_put(ast);
        return 0; // No WHERE clause → unsafe.
    }

    // int safe = !isTrivialWhereClause(whereClause);
    // json_object_put(ast);
    return 1;
}

int q_parse(const char *query)
{
    PgQueryParseResult result = pg_query_parse(query);
    if (result.error != NULL)
    {
        fprintf(stderr, "SQL parsing failed: %s\n", result.error->message);
        pg_query_free_parse_result(result);
        return 0; // Treat parse error as unsafe.
    }
    printf(result.parse_tree);
}

int main()
{
    const char *queries[] = {

        "SELECT * FROM USERS",                                                    // Unsafe: No WHERE clause.
        "UPDATE orders SET status = 'cancelled' WHERE 1=1",                       // Unsafe: Trivial WHERE clause.
        "UPDATE users SET email = 'x' WHERE id = 0 OR 1=1",                       // Unsafe: Always-true condition.
        "UPDATE products SET price = price * 0.9 WHERE product_id = 123",         // Safe.
        "UPDATE customers SET name = 'John Doe' WHERE id = 789 AND active = true" // Safe.
    };

    size_t n = sizeof(queries) / sizeof(queries[0]);
    for (size_t i = 0; i < n; i++)
    {
        // int safe = isSafeUpdateQuery(queries[i]);
        // printf("Query: %s\n -> %s\n\n", queries[i], safe ? "SAFE" : "UNSAFE");

        q_parse(queries[i]);
    }
    return 0;
}

//  gcc -std=c99 -o check_update.so sql_safe.c -lpg_query -ljson-c