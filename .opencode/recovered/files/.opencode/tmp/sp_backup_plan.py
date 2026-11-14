import shutil, datetime, os
root = '/mnt/f/AEAD'
f = 'plan.md'
src = os.path.join(root, '.opencode', f)
ts = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
bakdir = os.path.join(root, '.opencode', 'backups')
os.makedirs(bakdir, exist_ok=True)
dst = os.path.join(bakdir, f + '.' + ts)
shutil.copy2(src, dst)
print(dst)

