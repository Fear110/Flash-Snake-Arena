"""Actor registry for the Flash arena. Both leader and mini use the same key."""
import importlib

FLASH = ['flash_astra_v2', 'flash_deepseek_v2', 'flash_doubao_v2', 'flash_ernie_v2', 'flash_glm_v2', 'flash_hy4_v2', 'flash_kimi_v2', 'flash_ling_v2', 'flash_longcat_v2', 'flash_mimo_v2', 'flash_minimax_v2', 'flash_qwen_v2', 'flash_sage_v2', 'flash_sensenova_v2', 'flash_sol_v2', 'flash_step_v2', 'flash_terra_v2']
KEYS = FLASH + ['gemini']
ALL = KEYS

def mod(key):
    if key not in KEYS:
        raise KeyError(key)
    return importlib.import_module('voxchars.' + key)

def build(key, team=None, *, mini=False):
    module = mod(key)
    return module.build(team, mini=mini) if key in FLASH else module.build(team)

def color(key):
    return mod(key).COLOR
