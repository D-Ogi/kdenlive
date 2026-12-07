# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
# Expression engine: JavaScript expressions on effect parameters. The JavaScript engine is the copy in quickjs/
# (see quickjs/PROVENANCE)

add_subdirectory(quickjs)

# --- Expression engine (C++) ---
set(kdenlive_SRCS
    ${kdenlive_SRCS}
    expressions/expressionengine.cpp
    expressions/expressionfunctions.cpp
    expressions/expressioncache.cpp
    expressions/expressiontemplaterepository.cpp
    PARENT_SCOPE
)
