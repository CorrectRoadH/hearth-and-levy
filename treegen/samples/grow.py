"""Grows plants from Python, with nothing but the standard library.

    python grow.py <treegen.dll or libtreegen.so> "Common Poppy" [setting value]...
"""
import ctypes as c
import sys


class Image(c.Structure):
    _fields_ = [("texels", c.POINTER(c.c_uint8)), ("width", c.c_uint32), ("height", c.c_uint32), ("levels", c.c_uint32)]


class Part(c.Structure):
    _fields_ = [
        ("size", c.c_uint32), ("is_leaf", c.c_uint32), ("vertex_count", c.c_uint32), ("index_count", c.c_uint32),
        ("positions", c.POINTER(c.c_float)), ("normals", c.POINTER(c.c_float)), ("colours", c.POINTER(c.c_float)),
        ("uvs", c.POINTER(c.c_float)), ("indices", c.POINTER(c.c_uint32)),
        ("colour", Image), ("normal", Image), ("orm", Image),
    ]


class TreeGen:
    def __init__(self, path):
        self.library = c.CDLL(path)
        self.library.tg_last_error.restype = c.c_char_p
        self.library.tg_species_name.restype = c.c_char_p

    def _call(self, name, *arguments):
        if getattr(self.library, name)(*arguments):
            raise RuntimeError(self.library.tg_last_error().decode())

    def species(self):
        return [self.library.tg_species_name(i).decode() for i in range(self.library.tg_species_count())]

    def grow(self, species, **settings):
        """Returns one dictionary for the wood and one for the leaves, as far as the plant has them."""
        recipe, plant = c.c_void_p(), c.c_void_p()
        self._call("tg_recipe_create", species.encode(), c.byref(recipe))
        try:
            for name, value in settings.items():
                if isinstance(value, str):
                    self._call("tg_recipe_set_text", recipe, name.encode(), value.encode())
                else:
                    self._call("tg_recipe_set_number", recipe, name.encode(), c.c_double(value))
            self._call("tg_grow", recipe, c.byref(plant))
        finally:
            self.library.tg_recipe_destroy(recipe)
        parts = []
        for i in range(self.library.tg_plant_part_count(plant)):
            part = Part(size=c.sizeof(Part))
            self._call("tg_plant_part", plant, i, c.byref(part))
            texels = part.colour.width * part.colour.height * 4
            parts.append({
                "is_leaf": bool(part.is_leaf),
                "positions": part.positions[: part.vertex_count * 3],
                "indices": part.indices[: part.index_count],
                "colour": (part.colour.width, c.string_at(part.colour.texels, texels)),
            })
        self.library.tg_plant_destroy(plant)
        return parts


if __name__ == "__main__":
    library, species, *words = sys.argv[1:]
    settings = {}
    for name, value in zip(words[::2], words[1::2]):
        try:
            settings[name] = float(value)
        except ValueError:
            settings[name] = value
    for part in TreeGen(library).grow(species, **settings):
        print("leaves:" if part["is_leaf"] else "wood:", len(part["positions"]) // 3, "vertices,",
              len(part["indices"]) // 3, "triangles, a picture of", part["colour"][0], "texels")
