# palliative_vm/__init__.py
from .assembler import ALERTS, SENSORS, assemble
from .engine import PatientSnapshot, PalliativeVM

__version__ = "0.1.0"
__all__ = ["ALERTS", "SENSORS", "PatientSnapshot", "PalliativeVM", "assemble"]