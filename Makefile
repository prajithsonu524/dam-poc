# Name of the module (without the .so extension)
MODULES = dam_ext

# Path to pg_config (adjust if needed)
PG_CONFIG = pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)

# Add any additional include paths (e.g. for json-c and pg_query)
# You may need to adjust these paths if your headers are elsewhere.
CFLAGS += -I/usr/include/json-c -I/usr/local/include/


# Tell the linker to use the shared json-c library.
# Using "-l:libjson-c.so" forces linking against the shared object.
LDFLAGS += -L/usr/lib/aarch64-linux-gnu/ -l:libjson-c.so -L/usr/local/lib/ -lpg_query

# Ensure position independent code (should be set automatically by PGXS,
# but adding it explicitly does no harm).
CFLAGS += -fPIC

# The install target will copy the built shared object into the PostgreSQL
# library directory (the output of "pg_config --pkglibdir").
install:
	@echo "Installing $(MODULES).so to PostgreSQL lib directory..."
	@cp $(MODULES).so `$$( $(PG_CONFIG) --pkglibdir )`
	@echo "Installation complete."

include $(PGXS)
