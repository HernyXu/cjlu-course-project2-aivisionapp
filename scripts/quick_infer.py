# -*- coding: utf-8 -*-
"""
车牌识别快速测试脚本
直接用 Python 测试推理，不需要编译 Qt 程序

用法：
  pip install ultralytics
  python quick_infer.py --model best.pt --source ./test_images
"""
import argparse, os, time
from pathlib import Path

def run(model_path, source, conf=0.5, iou=0.45, imgsz=640, device='cpu', save=True):
    try:
        from ultralytics import YOLO
    except ImportError:
        print("请先安装: pip install ultralytics")
        return

    print(f"模型: {model_path}")
    print(f"输入: {source}")
    print("─" * 50)

    model = YOLO(model_path)
    t0 = time.time()
    results = model.predict(
        source=source, conf=conf, iou=iou,
        imgsz=imgsz, device=device,
        save=save, save_txt=True, save_conf=True,
        verbose=True,
    )
    t1 = time.time()

    total = 0
    for r in results:
        if r.boxes is None: continue
        n = len(r.boxes)
        total += n
        print(f"\n检测到 {n} 个目标:")
        for i, b in enumerate(r.boxes):
            cls_id = int(b.cls[0])
            conf_v = float(b.conf[0])
            xywhn  = b.xywhn[0].tolist()
            print(f"  #{i+1:2d} [{model.names[cls_id]:20s}]  "
                  f"conf={conf_v:.3f}  "
                  f"cx={xywhn[0]:.4f} cy={xywhn[1]:.4f} "
                  f"w={xywhn[2]:.4f} h={xywhn[3]:.4f}")

    elapsed = t1 - t0
    fps = len(results) / elapsed if elapsed > 0 else 0
    print(f"\n总目标数: {total}  耗时: {elapsed:.3f}s  FPS: {fps:.2f}")
    if results:
        print(f"结果保存至: {results[0].save_dir}")

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='车牌识别快速推理')
    parser.add_argument('--model',  required=True, help='模型路径 (.pt/.onnx)')
    parser.add_argument('--source', required=True, help='输入源（图片/视频/目录/摄像头索引）')
    parser.add_argument('--conf',   type=float, default=0.5, help='置信度阈值')
    parser.add_argument('--iou',    type=float, default=0.45, help='IOU阈值')
    parser.add_argument('--imgsz',  type=int,   default=640,  help='输入尺寸')
    parser.add_argument('--device', default='cpu', help='推理设备(cpu/0/mps)')
    parser.add_argument('--no-save', action='store_true', help='不保存结果')
    args = parser.parse_args()

    run(args.model, args.source, args.conf, args.iou,
        args.imgsz, args.device, not args.no_save)
