import os
import sys

# 1. 目标文件后缀 (只看代码和配置)
TARGET_EXTENSIONS = {'.h', '.hpp', '.c', '.cpp', '.cc', '.txt', '.cmake'}
TARGET_FILENAMES = {'CMakeLists.txt'}

# 2. 【关键】要彻底忽略的目录 (屏蔽构建产物和依赖库)
IGNORE_DIRS = {
    'build', 'out', 'bin', 'lib',
    'cmake-build-debug', 'cmake-build-release',
    'CMakeFiles', '.git', '.idea', '.vscode', '.DS_Store',
    '_deps',                  # 自动下载的依赖源码
    'googletest-src',         # GTest 源码
    'googletest-build',
    'googlebenchmark-src',    # Benchmark 源码
    'googlebenchmark-build'
}

def is_target_file(filename):
    return (os.path.splitext(filename)[1] in TARGET_EXTENSIONS) or \
        (filename in TARGET_FILENAMES)

def run_dump(startpath):
    print(f"Project Root: {os.path.abspath(startpath)}")
    print("=" * 60)

    # 遍历目录
    for root, dirs, files in os.walk(startpath):
        # 【过滤逻辑】原地修改 dirs 列表，阻止进入忽略的文件夹
        dirs[:] = [d for d in dirs if d not in IGNORE_DIRS]

        # 打印当前文件夹路径 (相对路径)
        rel_path = os.path.relpath(root, startpath)
        if rel_path == ".": rel_path = ""

        # 打印目录结构
        level = rel_path.count(os.sep)
        if rel_path:
            print(f"\n📁 {rel_path}")

        for f in files:
            if is_target_file(f):
                file_path = os.path.join(root, f)
                print(f"   📄 {f}")

                # 直接打印文件内容
                print(f"   {'-'*20} START CODE {'-'*20}")
                try:
                    with open(file_path, 'r', encoding='utf-8', errors='ignore') as f_obj:
                        content = f_obj.read()
                        # 防止打印太长（例如 accidentally opened a huge log file）
                        if len(content.splitlines()) > 800:
                            print(f"      [File too long, first 20 lines only...]")
                            print('\n'.join(content.splitlines()[:20]))
                        else:
                            print(content)
                except Exception as e:
                    print(f"      [Error reading file: {e}]")
                print(f"   {'-'*20}  END CODE  {'-'*20}")

if __name__ == "__main__":
    path = os.getcwd()
    if len(sys.argv) > 1:
        path = sys.argv[1]
    run_dump(path)