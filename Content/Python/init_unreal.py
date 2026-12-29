import unreal

if hasattr(unreal, "ToolMenus") and unreal.ToolMenus.get():
    import blaster_skins
    blaster_skins.install_menu()
