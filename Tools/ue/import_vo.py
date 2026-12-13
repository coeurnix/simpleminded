"""Import (or reimport) the mastered Overseer lines from SourceArt/Audio/VO into /Game/Audio/VO."""
import os, unreal
root = os.path.join(unreal.Paths.project_dir(), "SourceArt", "Audio", "VO")
names = os.environ.get("SM_VO", "").split(",") if os.environ.get("SM_VO") else [f[:-4] for f in os.listdir(root) if f.endswith(".wav")]
tasks = []
for n in names:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(root, n + ".wav")
    t.destination_path = "/Game/Audio/VO"
    t.replace_existing = True
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    unreal.log("SM_IMPORT %s -> %s" % (t.filename, list(t.imported_object_paths)))
