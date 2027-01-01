#pragma once

#include <md4c.h>

namespace gpui_kit::detail {
inline constexpr unsigned markdown_flags = MD_FLAG_NOHTML | MD_FLAG_PERMISSIVEAUTOLINKS | MD_FLAG_TABLES |
                                           MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS
#ifdef MD_FLAG_NO_TABLE_PADDING
                                           | MD_FLAG_NO_TABLE_PADDING
#endif
    ;
}  // namespace gpui_kit::detail
