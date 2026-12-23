// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tasks.h"

#include <functional>

// The tasks for an assistant, like Claude, over the Model Context Protocol. It can only read.
namespace Mcp
{
// The answer to one message; empty when it asks for none. load() fills the store, and says false when it can't.
QJsonObject answer(const QJsonObject &message, Tasks &store, const std::function<bool()> &load);
int serve(); // a message in each line of the input, an answer in each line of the output
}
