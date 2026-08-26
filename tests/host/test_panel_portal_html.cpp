#include <cassert>
#include <cstring>

#include "panel_portal_html.h"

int main()
{
    char output[128];
    assert(panel_portal_html_escape("Office & <Lab> \"A\'\"", output,
                                    sizeof(output)));
    assert(std::strcmp(output,
                       "Office &amp; &lt;Lab&gt; &quot;A&#39;&quot;") == 0);

    char too_small[5] = "bad";
    assert(!panel_portal_html_escape("&", too_small, sizeof(too_small)));
    assert(too_small[0] == '\0');
    assert(!panel_portal_html_escape(nullptr, output, sizeof(output)));

    assert(panel_portal_html_show_networks("scan=1"));
    assert(!panel_portal_html_show_networks(nullptr));
    assert(!panel_portal_html_show_networks(""));
    assert(!panel_portal_html_show_networks("scan=0"));
    assert(!panel_portal_html_show_networks("scan=1&unexpected=1"));
    return 0;
}
