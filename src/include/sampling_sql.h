/* Optional schema capability detected once per catalog, not once per acquisition. */
#ifndef AUTOMONITOR_SAMPLING_SQL_H
#define AUTOMONITOR_SAMPLING_SQL_H
#include <cppconn/resultset.h>
#include <cppconn/resultset_metadata.h>
inline bool has_sampling_column(sql::ResultSet &rows) {
    auto *meta = rows.getMetaData();
    for (unsigned i = 1; i <= meta->getColumnCount(); ++i)
        if (meta->getColumnLabel(i) == "periodo_lectura")
            return true;
    return false;
}
#endif
