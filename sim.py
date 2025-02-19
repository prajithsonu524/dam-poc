import multiprocessing
import socket
from psycopg2 import pool
from concurrent.futures import ThreadPoolExecutor
import time


def run_queries(start_event, server_name):
    # Wait until the main process signals to start
    start_event.wait()

    # Get the server's hostname (this simulates which server handled the query)

    # Each process creates its own connection pool
    connection_pool = pool.SimpleConnectionPool(
        1, 100, user='postgres', database='postgres', port='5432'
    )

    def execute_query(query, server_name):
        conn = connection_pool.getconn()
        try:
            with conn.cursor() as cur:
                # Execute the query; the query already includes a comment with the server name
                cur.execute(query)
            conn.commit()
        except Exception as e:
            print(f"Error executing query '{query}': {e}")
        finally:
            connection_pool.putconn(conn)

    # Create a list of queries. Each query includes the server name (as a comment) for logging purposes.
    queries = [
        "UPDATE users SET email='abc@sdasd.com'",
        "UPDATE users SET email = 'cancelled' WHERE username = 'aarya';",
        "INSERT INTO users (username, email) VALUES ('aarya', 'aarya@labex.io');"

        # for i in range(1, 101) same server different port test case.
    ]
    # Create a list of server names, one for each query (all identical in this case)
    server_names = [server_name] * len(queries)

    # Execute queries concurrently using threads. We use executor.map with two iterables.
    with ThreadPoolExecutor(max_workers=100) as executor:
        executor.map(execute_query, queries, server_names)

    connection_pool.closeall()


if __name__ == '__main__':
    # Create an event for synchronizing the start across processes
    start_event = multiprocessing.Event()

    # Launch three processes
    processes = []
    for i in range(3):
        p = multiprocessing.Process(target=run_queries, args=(start_event, i))
        p.start()
        processes.append(p)

    # Give processes a moment to start and wait on the event
    # time.sleep(1)

    # Signal all processes to start at the same time
    start_event.set()

    # Wait for all processes to finish
    for p in processes:
        p.join()
