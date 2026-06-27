# -*- coding: utf-8 -*-
"""
车牌识别数据集准备脚本
功能：
  1. 自动生成 data.yaml（YOLO训练配置文件）
  2. 拆分数据集为 train/val（默认 8:2）
  3. 检查数据集完整性

用法：
  python prepare_dataset.py --dataset ./my_images --output ./datasets/license_plate
"""
import os, sys, shutil, random, argparse
from pathlib import Path

def split_dataset(img_dir: str, label_dir: str, output_dir: str,
                  val_ratio: float = 0.2, seed: int = 42):
    img_dir   = Path(img_dir)
    label_dir = Path(label_dir)
    output    = Path(output_dir)

    exts = {'.jpg', '.jpeg', '.png', '.bmp', '.webp'}
    imgs = [f for f in img_dir.iterdir() if f.suffix.lower() in exts]

    if not imgs:
        print(f"[ERROR] 未找到图片文件：{img_dir}")
        sys.exit(1)

    random.seed(seed)
    random.shuffle(imgs)
    n_val = max(1, int(len(imgs) * val_ratio))
    val_imgs   = imgs[:n_val]
    train_imgs = imgs[n_val:]

    for split, img_list in [('train', train_imgs), ('val', val_imgs)]:
        (output / 'images' / split).mkdir(parents=True, exist_ok=True)
        (output / 'labels'  / split).mkdir(parents=True, exist_ok=True)
        for img in img_list:
            shutil.copy2(img, output / 'images' / split / img.name)
            lbl = label_dir / (img.stem + '.txt')
            if lbl.exists():
                shutil.copy2(lbl, output / 'labels' / split / lbl.name)
            else:
                # 空标注文件（背景图）
                (output / 'labels' / split / (img.stem + '.txt')).touch()

    print(f"[OK] train: {len(train_imgs)} 张  val: {len(val_imgs)} 张")
    return output

def write_yaml(output_dir: Path, class_names: list):
    yaml_path = output_dir / 'data.yaml'
    content = f"""# YOLO 数据集配置 - 车牌识别
path: {output_dir.resolve()}
train: images/train
val:   images/val

nc: {len(class_names)}
names: {class_names}
"""
    yaml_path.write_text(content, encoding='utf-8')
    print(f"[OK] 已生成 data.yaml: {yaml_path}")

def check_dataset(output_dir: Path):
    print("\n[检查] 数据集完整性...")
    total_ok, total_warn = 0, 0
    for split in ['train', 'val']:
        img_dir = output_dir / 'images' / split
        lbl_dir = output_dir / 'labels'  / split
        imgs = list(img_dir.glob('*.*')) if img_dir.exists() else []
        for img in imgs:
            lbl = lbl_dir / (img.stem + '.txt')
            if lbl.exists():
                total_ok += 1
            else:
                print(f"  [WARN] 缺少标注: {img.name}")
                total_warn += 1
    print(f"[检查完成] 正常: {total_ok}  警告: {total_warn}")

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='车牌识别数据集准备')
    parser.add_argument('--images',  required=True, help='原始图片目录')
    parser.add_argument('--labels',  required=True, help='标注文件目录（与图片同名.txt）')
    parser.add_argument('--output',  default='./datasets/license_plate', help='输出目录')
    parser.add_argument('--val',     type=float, default=0.2, help='验证集比例')
    parser.add_argument('--classes', nargs='+', default=['license_plate','vehicle'],
                        help='类别名称')
    args = parser.parse_args()

    output = split_dataset(args.images, args.labels, args.output, args.val)
    write_yaml(output, args.classes)
    check_dataset(output)
    print("\n✅ 数据集准备完成！")
    print(f"   data.yaml 路径: {output / 'data.yaml'}")
    print("   下一步: 在 AIVisionApp 中加载此 data.yaml 开始训练")
