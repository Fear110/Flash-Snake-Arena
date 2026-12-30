"""Flash V2 policies only. No Blender dependency or source-workspace lookup."""


def is_flash(key):
    return key.startswith('flash_') and key.endswith('_v2')


def cache_key(key, mini):
    # Old actors still share their original template and cached faces.
    return (key, bool(mini)) if is_flash(key) else key


def protected_cell(key, cell):
    # Cat ears use two hair colours in the author's source art.
    x, y, z = cell[:3]
    return key == 'flash_longcat_v2' and z >= 13 and y in (-1, 0) and (x <= -3 or x >= 2)


def protected_slab(key, slab):
    # The K pin's lower rim shares Kimi's hair shadow colour.
    return key == 'flash_kimi_v2' and slab[2] <= -4.4


# Hy4's fixed ink/pearl split and all other original enamel, clothing, skin
# and eye colours are outside PAL's five dye slots. Only the highlights,
# gradient and loose locks take the owner's palette on Hy4.
