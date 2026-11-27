/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "version_extractors.h"
#include "compound_version_extractor.h"
#include "query_string_version_extractor.h"
#include "version_header_version_extractor.h"
#include "referer_header_version_extractor.h"
#include "cookie_version_extractor.h"
#include "default_version_extractor.h"

baibulo_version_extractor baibulo_get_version_extractor(apr_pool_t *p,
                                                        const char *cookie_name,
                                                        const char *default_version)
{
    baibulo_version_extractor chain[5];

    chain[0] = baibulo_query_string_version_extractor();
    chain[1] = baibulo_version_header_version_extractor();
    chain[2] = baibulo_referer_header_version_extractor();
    chain[3] = baibulo_cookie_version_extractor(cookie_name);
    chain[4] = baibulo_default_version_extractor(default_version);

    return baibulo_compound_version_extractor(p, chain, 5);
}

baibulo_version_extractor baibulo_put_version_extractor(apr_pool_t *p)
{
    baibulo_version_extractor chain[2];

    chain[0] = baibulo_query_string_version_extractor();
    chain[1] = baibulo_version_header_version_extractor();

    return baibulo_compound_version_extractor(p, chain, 2);
}
