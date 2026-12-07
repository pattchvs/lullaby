import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).parent / "lib"))
SCENES = Path(__file__).parent.parent / "tests/scenes"


@pytest.fixture
def smoke_scene():
    return SCENES / "smoke.sif"


@pytest.fixture
def rig_scene():
    return SCENES / "rig.sif"


@pytest.fixture
def palette_scene():
    return SCENES / "palette.sif"
