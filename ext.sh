#!/bin/bash

gcc -fPIC -shared dam_ext.c -o dam_ext.so \
    -I/usr/include/postgresql/17/server \
    # -I/usr/local/include -I/usr/include/json-c \
    # -L/usr/local/lib -lpg_query \
    # -Wl,--no-as-needed -L/usr/lib/aarch64-linux-gnu -ljson-c \
    # -Wl,-rpath,/usr/local/lib -Wl,-rpath,/usr/lib/aarch64-linux-gnu

  

sudo cp dam_ext.so /usr/lib/postgresql/17/lib/dam_ext.so



sudo systemctl restart postgresql