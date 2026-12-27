# golden_cas_sg: CAS data, scene graph resources and image codecs on synthetic inputs
# (standalone/tests/golden_cas_sg.cpp).
# GRAPHICS: the material and texture classes reach the graphics library's statics; no device is made.
ts2_add_golden_test(golden_cas_sg standalone/tests/golden_cas_sg.cpp GRAPHICS)
