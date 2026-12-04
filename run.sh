#!/bin/sh
# Lance le visualiseur sans les variables du VS Code snap
dossier=$(dirname "$0")
exec env -u GSETTINGS_SCHEMA_DIR -u GTK_PATH -u GTK_EXE_PREFIX -u GTK_IM_MODULE_FILE \
         -u GIO_MODULE_DIR -u LOCPATH \
         XDG_DATA_DIRS=/usr/local/share:/usr/share:/var/lib/snapd/desktop \
         "$dossier/build/visualiseur" "$@"
