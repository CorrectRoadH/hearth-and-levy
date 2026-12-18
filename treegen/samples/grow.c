/* Grows one plant and writes it as a Wavefront .obj file with colours at its vertices.
 *
 *   grow "Silver Birch" birch.obj [setting value]...
 *   grow "English Oak" oak.obj height 9 habit winter
 */
#include <stdio.h>
#include <stdlib.h>
#include <treegen/treegen.h>

static int fail(void) {
  fprintf(stderr, "%s\n", tg_last_error());
  return 1;
}

int main(int count, char** words) {
  if (count < 3) {
    printf("grow <species> <file.obj> [setting value]...\n%u species are known, such as %s\n", tg_species_count(), tg_species_name(0));
    return 1;
  }
  tg_recipe* recipe;
  if (tg_recipe_create(words[1], &recipe)) return fail();
  for (int i = 3; i + 1 < count; i += 2) {
    char* end;
    const double number = strtod(words[i + 1], &end);
    if (*end ? tg_recipe_set_text(recipe, words[i], words[i + 1]) : tg_recipe_set_number(recipe, words[i], number)) return fail();
  }
  tg_plant* plant;
  if (tg_grow(recipe, &plant)) return fail();
  tg_recipe_destroy(recipe);

  FILE* file = fopen(words[2], "w");
  if (!file) return 1;
  uint32_t first = 1;
  for (uint32_t i = 0; i < tg_plant_part_count(plant); i++) {
    tg_part part = TG_INIT(tg_part);
    if (tg_plant_part(plant, i, &part)) return fail();
    printf("%s: %u vertices, %u triangles, pictures of %u texels\n", part.is_leaf ? "leaves" : "wood", part.vertex_count,
           part.index_count / 3, part.colour.width);
    fprintf(file, "o %s\n", part.is_leaf ? "leaves" : "wood");
    for (uint32_t v = 0; v < part.vertex_count; v++) {
      const float *p = part.positions + 3 * v, *c = part.colours + 3 * v;
      fprintf(file, "v %g %g %g %g %g %g\n", p[0], p[1], p[2], c[0], c[1], c[2]);
    }
    for (uint32_t v = 0; v < part.vertex_count; v++) fprintf(file, "vt %g %g\n", part.uvs[2 * v], part.uvs[2 * v + 1]);
    for (uint32_t k = 0; k < part.index_count; k += 3) {
      const uint32_t a = first + part.indices[k], b = first + part.indices[k + 1], c = first + part.indices[k + 2];
      fprintf(file, "f %u/%u %u/%u %u/%u\n", a, a, b, b, c, c);
    }
    first += part.vertex_count;
  }
  fclose(file);
  tg_plant_destroy(plant);
  return 0;
}
