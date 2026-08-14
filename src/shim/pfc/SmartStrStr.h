//
//  SmartStrStr.h
//  foo_scrobbler_yin
//
//  (c) 2026 by Konstantinos Kyriakopoulos
//

#pragma once

#include <foobar_shim.h>

class SmartStrStr
{
  public:
    static const SmartStrStr& global();

    // Decomposes, strips combining marks, then case-folds.
    [[nodiscard]] pfc::string8 transformStr(const char* input) const;
};
