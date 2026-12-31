// SPDX-License-Identifier: MIT
#include "Network.h"

#include <bps/bps.h>
#include <bps/netstatus.h>

// Marked as deprecated, but known to work on 10.3.3.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

bool onMobileData()
{
    static const bool ready = bps_initialize() == BPS_SUCCESS;
    char *name = 0;
    bool mobile = false;
    if (ready && netstatus_get_default_interface(&name) == BPS_SUCCESS && name) {
        netstatus_interface_details_t *details = 0;
        if (netstatus_get_interface_details(name, &details) == BPS_SUCCESS && details) {
            mobile = netstatus_interface_get_type(details) == NETSTATUS_INTERFACE_TYPE_CELLULAR;
            netstatus_free_interface_details(&details);
        }
        bps_free(name);
    }
    return mobile;
}
