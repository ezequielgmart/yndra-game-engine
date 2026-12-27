# This Source Code Form is subject to the terms of the Mozilla Public
# License, v. 2.0. If a copy of the MPL was not distributed with this
# file, You can obtain one at http://mozilla.org/MPL/2.0/.
import aurora

def is_key_down(key: aurora.Key) -> bool:
    """static input read. Returns False if the world has no input."""
    inp = aurora.world.get_input()
    return inp is not None and inp.is_key_down(key)