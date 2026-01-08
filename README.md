# Database Activity Monitoring Tool - Working Prototype

# Pre requisites:

Ensure that in your `pg_hba.conf` file you have given proper permissions so that you terminal can access the postgres server while running command 2 below.

# Commands to run the program

1. To Compile run:
   ```sh
   gcc -shared -fPIC -o dam.so dam.c -ldl -I/usr/include/postgresql
   ```
2. To load it while running pg server run:
   ```sh
   LD_PRELOAD=./dam.so psql -U postgres -d postgres
   ```
