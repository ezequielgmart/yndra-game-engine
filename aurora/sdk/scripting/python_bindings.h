// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

namespace aurora {

/*
  PythonBindings
  --------------
  Exposes the engine's core types to Python through a module named "aurora".
  The module itself is defined in python_bindings.cpp via PYBIND11_EMBEDDED_MODULE,
  which pybind11 registers automatically at static-init time.

  There is nothing to call from C++: pybind11's embedded-module macro sets up
  the Python module without further intervention. This header exists only to
  document the integration point and (optionally) let other TUs check for the
  symbol. Kept empty on purpose so no extra glue is required.

  IMPORTANT: including this header is NOT needed to register the bindings.
  The mere fact that python_bindings.cpp is part of the target causes the
  embedded module to be defined. See python_bindings.cpp.
*/

} // namespace aurora