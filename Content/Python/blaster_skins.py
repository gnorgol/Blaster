"""Blaster skin registration for UE 5.9. Keep the assembled Blueprint intact."""
import unreal as u

CATALOG = "/Game/Characters/Skins/DA_BlasterSkins"
BODY_SLOTS = ("Body", "Face", "Torso", "Legs", "Feet")
HAIR_SLOTS = ("Hair", "Beard", "Mustache", "Eyebrows", "Eyelashes", "Fuzz")


def _components(bp):
    lib = u.SubobjectDataBlueprintFunctionLibrary
    sub = u.get_engine_subsystem(u.SubobjectDataSubsystem)
    for handle in sub.k2_gather_subobject_data_for_blueprint(bp):
        part = lib.get_object_for_blueprint(lib.get_data(handle), bp)
        if part:
            yield part.get_name().removesuffix("_GEN_VARIABLE"), part


def _change_top(spec, material):
    mesh = spec.get_editor_property("mesh")
    overrides = list(spec.get_editor_property("materials"))
    # The same garment can appear in several slots, in different orders per LOD.
    slots = list(mesh.get_editor_property("materials"))
    changed = False
    for index, slot in enumerate(slots):
        tag = str(slot.get_editor_property("material_slot_name")).lower()
        if len(slots) == 1 or any(word in tag for word in ("shirt", "jacket", "hoodie", "crewneck")):
            while len(overrides) <= index:
                overrides.append(None)
            overrides[index] = material
            changed = True
    if not changed:
        raise ValueError("Aucun emplacement de haut reconnu sur cette tenue.")
    spec.set_editor_property("materials", overrides)
    return spec


def _variant(base, name, portrait, material):
    # Reuse the fitted in-game body, clothing and LODs, even when the Creator
    # source still has its original proportions and default outfit.
    variant = base.copy()
    meshes = {str(k): v.copy() for k, v in variant.get_editor_property("meshes").items()}
    meshes["Torso"] = _change_top(meshes["Torso"], material)
    variant.set_editor_property("meshes", meshes)
    variant.set_editor_property("skin_id", name)
    variant.set_editor_property("display_name", name.replace("_", " "))
    variant.set_editor_property("portrait", portrait)
    return variant


def _mesh_part(component, shirt=None):
    result = u.BlasterSkinMesh()
    result.set_editor_property("mesh", component.get_editor_property("skeletal_mesh_asset"))
    result.set_editor_property("materials", component.get_editor_property("override_materials"))
    return _change_top(result, shirt) if shirt else result


def make_skin(bp, portrait, shirt=None, accent=(0.33, 1, 0.8)):
    """Read the assembled Blueprint without spawning it or editing its defaults."""
    name = bp.get_name().removeprefix("BP_")
    if shirt:
        name = shirt.get_name().removeprefix("MI_")
    if not name or name.lower() == "none":
        raise ValueError("Donne un nom unique au personnage ou à la variante.")

    if shirt:
        source_id = bp.get_name().removeprefix("BP_").casefold()
        catalog = u.load_asset(CATALOG)
        for base in catalog.get_editor_property("skins"):
            if str(base.get_editor_property("skin_id")).casefold() == source_id:
                return _variant(base, name, portrait, shirt)
        # A reassembled character may keep its save ID under a different Blueprint name.
        body = dict(_components(bp)).get("Body")
        if isinstance(body, u.SkeletalMeshComponent):
            mesh = body.get_editor_property("skeletal_mesh_asset")
            for base in catalog.get_editor_property("skins"):
                body_mesh = base.get_editor_property("meshes")["Body"].get_editor_property("mesh")
                if mesh and body_mesh == mesh and mesh.get_name().casefold() == f"skm_{source_id}_bodymesh":
                    return _variant(base, name, portrait, shirt)

    parts = dict(_components(bp))
    sync = next((p for p in parts.values() if isinstance(p, u.LODSyncComponent)), None)
    if not sync or "Face" not in parts or "Body" not in parts:
        raise ValueError("Choisis un Blueprint MetaHuman assemblé avec Body, Face et LODSync.")
    meshes = {n: u.BlasterSkinMesh() for n in BODY_SLOTS}
    grooms = {n: u.BlasterSkinGroom() for n in HAIR_SLOTS}
    aliases = {"SkeletalMesh": "Torso", "SkeletalMesh1": "Legs", "SkeletalMesh2": "Feet"}
    used = set()
    for key, part in parts.items():
        slot = aliases.get(key, key)
        if isinstance(part, u.SkeletalMeshComponent):
            if not part.get_editor_property("skeletal_mesh_asset"):
                continue
            if slot not in meshes or slot in used:
                raise ValueError(f"Pièce non prise en charge : {key}. Vérifie la tenue dans Creator.")
            meshes[slot] = _mesh_part(part, shirt if slot == "Torso" else None)
            used.add(slot)
        elif isinstance(part, u.GroomComponent):
            groom = part.get_editor_property("groom_asset")
            if not groom:
                continue
            binding = part.get_editor_property("binding_asset")
            if slot not in grooms or not binding:
                raise ValueError(f"Coiffure non compatible ou liaison absente pour {key}.")
            spec = grooms[slot]
            spec.set_editor_property("groom", groom)
            spec.set_editor_property("binding", binding)
            spec.set_editor_property("materials", part.get_editor_property("override_materials"))
    if not {"Body", "Face", "Torso"}.issubset(used):
        raise ValueError("Le corps, la tête ou la tenue manque. Vérifie l’assemblage optimisé.")
    anim = parts["Face"].get_editor_property("anim_class")
    if not anim:
        raise ValueError("Animation du visage absente.")
    lod_map = {aliases.get(str(k), str(k)): v
               for k, v in sync.get_editor_property("custom_lod_mapping").items()
               if aliases.get(str(k), str(k)) in used or str(k) in grooms}
    skin = u.BlasterSkin()
    for key, value in dict(
        skin_id=name, display_name=name.replace("_", " "), portrait=portrait,
        accent=u.LinearColor(*accent, 1), face_anim_class=anim, meshes=meshes, grooms=grooms,
        lod_count=sync.get_editor_property("num_lods"), lod_mapping=lod_map).items():
        skin.set_editor_property(key, value)
    return skin


def _fit_creator_hair(skin):
    """Use the full Creator groom if it matches this card-only assembly."""
    mapping = skin.get_editor_property("lod_mapping")
    if skin.get_editor_property("lod_count") != 3 or "Hair" not in mapping:
        return
    levels = mapping["Hair"].copy()
    if list(levels.get_editor_property("mapping")) != [3, 5, 7]:
        return
    grooms = skin.get_editor_property("grooms")
    hair = grooms["Hair"].copy()
    original = hair.get_editor_property("groom")
    if not original or not original.get_name().startswith("Hair_"):
        return
    cut = original.get_name()
    suffix = "" if cut == "Hair_S_BrushCut" else "_Binding"
    source = u.load_asset(f"/MetaHumanCharacter/Optional/Grooms/Bindings/Hair/{cut}{suffix}")
    if not source or not source.groom or not source.source_skeletal_mesh:
        return

    # Keep the character's own material overrides, including its original colour.
    def slots(asset):
        return [s.get_editor_property("slot_name") for s in asset.get_editor_property("hair_groups_materials")]

    if slots(original) != slots(source.groom):
        return
    face = skin.get_editor_property("meshes")["Face"].get_editor_property("mesh")
    name = skin.get_editor_property("skin_id")
    path = f"/Game/Characters/Skins/Studio/Hair/GB_{name}_{cut[5:]}"
    fit = u.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else None
    if not fit:
        fit = u.GroomLibrary.create_new_groom_binding_asset_with_path(
            path, source.groom, face, source.num_interpolation_points,
            source.source_skeletal_mesh, source.matching_section)
        if not fit or not u.EditorAssetLibrary.save_loaded_asset(fit, False):
            u.log_warning(f"BlasterTools - Liaison indisponible pour {name}. Coiffure assemblée conservée.")
            return
    if fit.groom != source.groom or fit.target_skeletal_mesh != face:
        return

    hair.set_editor_property("groom", source.groom)
    hair.set_editor_property("binding", fit)
    grooms["Hair"] = hair
    levels.set_editor_property("mapping", [0, 3, 5])
    mapping["Hair"] = levels
    skin.set_editor_property("grooms", grooms)
    skin.set_editor_property("lod_mapping", mapping)


def append_skins(new_skins):
    catalog = u.load_asset(CATALOG)
    old = list(catalog.get_editor_property("skins"))
    ids = {str(s.get_editor_property("skin_id")).casefold() for s in old}
    for skin in new_skins:
        key = str(skin.get_editor_property("skin_id"))
        if key.casefold() in ids:
            raise ValueError(f"Le skin {key} existe déjà. Choisis un autre nom pour la variante.")
        ids.add(key.casefold())
    for skin in new_skins:
        _fit_creator_hair(skin)
    with u.ScopedEditorTransaction("Blaster - Ajouter des skins"):
        catalog.modify()
        catalog.set_editor_property("skins", old + new_skins)
        if not u.EditorAssetLibrary.save_loaded_asset(catalog, False):
            catalog.set_editor_property("skins", old)
            raise RuntimeError("Échec de l’enregistrement du catalogue. Vérifie les droits d’écriture.")


def add_selection():
    try:
        assets = u.EditorUtilityLibrary.get_selected_assets()
        blueprints = [a for a in assets if isinstance(a, u.Blueprint)]
        textures = [a for a in assets if isinstance(a, u.Texture2D)]
        materials = [a for a in assets if isinstance(a, u.MaterialInstanceConstant)]
        if (len(blueprints) != 1 or len(textures) != 1 or len(materials) > 1
                or len(assets) != 2 + len(materials)):
            raise ValueError("Sélectionne un BP_MetaHuman assemblé et une texture de portrait. "
                             "Pour une variante, ajoute une instance de matériau du haut.")
        skin = make_skin(blueprints[0], textures[0], materials[0] if materials else None)
        append_skins([skin])
        message = f"{skin.get_editor_property('display_name')} est disponible pour les joueurs et les bots. Relance la partie."
    except Exception as exc:
        message = str(exc)
        u.log_warning(f"BlasterTools - {message}")
    u.EditorDialog.show_message("Blaster", message, u.AppMsgType.OK)


def install_menu():
    menus = u.ToolMenus.get()
    if not menus:
        return
    menu = menus.extend_menu("LevelEditor.MainMenu.Tools")
    entry = u.ToolMenuEntry(name="BlasterAddSkin", type=u.MultiBlockType.MENU_ENTRY)
    entry.set_label("Blaster – Ajouter un skin")
    entry.set_tool_tip("Sélectionne un Blueprint MetaHuman et son portrait dans le navigateur de contenu.")
    entry.set_string_command(u.ToolMenuStringCommandType.PYTHON, "",
                             "import blaster_skins; blaster_skins.add_selection()")
    menu.add_menu_entry("Blaster", entry)
    menus.refresh_all_widgets()
