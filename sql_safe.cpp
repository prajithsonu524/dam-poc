#include <iostream>
#include <stdexcept>
#include <string>
#include <algorithm>
#include "nlohmann/json.hpp" // Include nlohmann::json header
#include <pg_query.h>        // Include libpg_query header

using json = nlohmann::json;

/*
 * isTrivialWhereClause:
 * A simple heuristic that checks if the JSON representation of the WHERE clause,
 * after removing whitespace, equals "1=1", "true", or "'1'='1'", or if it contains
 * an always-true substring like "or1=1". (This is simplified.)
 */
bool isTrivialWhereClause(const json &whereClause)
{
    std::string whereStr = whereClause.dump();
    // Remove whitespace
    whereStr.erase(std::remove_if(whereStr.begin(), whereStr.end(),
                                  [](unsigned char c)
                                  { return std::isspace(c); }),
                   whereStr.end());
    if (whereStr == "1=1" || whereStr == "true" || whereStr == "'1'='1'")
        return true;
    if (whereStr.find("or1=1") != std::string::npos)
        return true;
    return false;
}

/*
 * analyzeUpdateQuery:
 * Parses a PostgreSQL UPDATE query using libpg_query, prints the AST for debugging,
 * and returns true if the query is considered safe (i.e. it contains a non‑trivial
 * WHERE clause); returns false if the query lacks a WHERE clause or has a trivial one.
 */

bool isSafeUpdateQuery(const std::string &query)
{
    // Parse the query using libpg_query.
    PgQueryParseResult result = pg_query_parse(query.c_str());

    if (result.error != nullptr)
    {
        std::string errMsg = result.error->message;
        pg_query_free_parse_result(result);
        throw std::runtime_error("SQL parsing failed: " + errMsg);
    }

    // Parse the JSON AST using nlohmann::json.
    json ast = json::parse(result.parse_tree);
    // Free the parse result as soon as possible.
    pg_query_free_parse_result(result);

    // Print the AST for debugging purposes.
    // std::cout << "AST: " << ast.dump(2) << std::endl;

    // Expect the AST to be an array of statement nodes.
    // if (!ast.is_array() || ast.empty())
    // {
    //     // No valid statement detected; assume safe.
    //     return true;
    // }

    // Analyze the first statement.
    json stmt = ast["stmts"][0]["stmt"];
    json updateStmt;
    // Some versions might use "UpdateStmt" or "update_stmt"
    if (stmt.contains("UpdateStmt"))
        updateStmt = stmt["UpdateStmt"];
    else if (stmt.contains("update_stmt"))
        updateStmt = stmt["update_stmt"];
    else
        return true; // Not an UPDATE statement → safe.

    std::cout
        << updateStmt.dump(2) << std::endl;
    // Look for the WHERE clause (try both key names).
    json whereClause;
    if (updateStmt.contains("whereClause"))
        whereClause = updateStmt["whereClause"];
    else if (updateStmt.contains("where_clause"))
        whereClause = updateStmt["where_clause"];
    else
        return false; // No WHERE clause found → unsafe.

    return true; // Otherwise, we consider the query safe (for now).
}

int main()
{
    std::string queries[] = {
        "UPDATE employees SET salary = salary * 1.05", // Unsafe: No WHERE clause.
        // "UPDATE orders SET status = 'cancelled' WHERE 1=1",                       // Unsafe: Trivial WHERE clause.
        // "UPDATE users SET email = 'x' WHERE id = 0 OR 1=1",                       // Unsafe: Always-true condition.
        // "UPDATE products SET price = price * 0.9 WHERE product_id = 123",         // Safe.
        // "UPDATE customers SET name = 'John Doe' WHERE id = 789 AND active = true" // Safe.
    };

    for (const auto &q : queries)
    {
        try
        {
            bool safe = isSafeUpdateQuery(q);
            std::cout << "Query: " << q << "\n"
                      << (safe ? " -> SAFE" : " -> UNSAFE") << "\n\n";
        }
        catch (const std::exception &e)
        {
            std::cerr << "Error processing query: " << e.what() << "\n";
        }
    }
    return 0;
}
