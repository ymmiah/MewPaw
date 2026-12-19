import pathlib,re,sys
R=pathlib.Path(__file__).resolve().parent.parent
ui=(R/"ui.html").read_text(); start=(R/"start.html").read_text()
fails=[]
for name,s in [("ui",ui),("start",start)]:
 for bad in ["silkBar","#splash","radial-gradient","#8B5CF6","Ask AutoMoto"]:
  if bad in s: fails.append(f"{name} contains {bad}")
 if re.search(r'[\U0001F300-\U0001FAFF☀-➿]',s): fails.append(f"{name} emoji")
for t in ["obsidian-gold","brushed-titanium","porcelain-pearl","emerald-vault"]:
 if t not in ui or not (R/f"themes/{t}.css").exists(): fails.append(f"theme {t}")
icons=list((R/"icons").glob("mp-icon-*.svg"))
if len(icons)<24: fails.append("icon pack")
for i in icons:
 s=i.read_text()
 if 'stroke-width="1.5"' not in s or "currentColor" not in s: fails.append(i.name)
print("FAIL",fails) if fails else print(f"ui_luxury {len(icons)} icons 4 themes OK")
sys.exit(1 if fails else 0)
