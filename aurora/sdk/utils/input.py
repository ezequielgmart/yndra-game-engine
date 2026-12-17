# utils/input_util.py -- optional thin wrapper 
import aurora

def is_key_down(key: aurora.Key) -> bool:
    """static input read. Returns False if the world has no input."""
    inp = aurora.world.get_input()
    return inp is not None and inp.is_key_down(key)