# The knob UI: engine, four skins and the texts, all header-only. The YAML glue
# lives in base/core.yaml, which talks to the single instance `knob::ui`.
import esphome.config_validation as cv

CODEOWNERS = ["@MichalZaniewicz"]
DEPENDENCIES = ["api", "font", "lvgl"]

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    pass
