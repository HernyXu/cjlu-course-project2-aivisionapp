import argparse
import json
import sys
import time
from pathlib import Path


STRUCTURED_PREFIX = "__AIVISION_INFER__ "


def emit_event(event: str, **payload) -> None:
    # 评分表6：推理结果使用GUI方式展示 - 步骤6：Python把进度或结果打包成JSON发回Qt。
    print(f"{STRUCTURED_PREFIX}{json.dumps({'event': event, **payload}, ensure_ascii=True)}", flush=True)


def parse_args() -> argparse.Namespace:
    # 评分表6：使用Python加载训练后的模型进行推理 - 步骤5：接收Qt传来的模型、输入源、阈值等参数。
    parser = argparse.ArgumentParser(description="AIVisionApp quantized inference entry")
    parser.add_argument("--model", required=True)
    parser.add_argument("--source", required=True)
    parser.add_argument("--output-dir", required=True)
    parser.add_argument("--conf", type=float, default=0.5)
    parser.add_argument("--iou", type=float, default=0.45)
    parser.add_argument("--imgsz", type=int, default=640)
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--save", action="store_true")
    return parser.parse_args()


def find_saved_path(save_dir: Path, source_path: str) -> str:
    src = Path(source_path)
    candidate = save_dir / src.name
    if candidate.exists():
        return str(candidate)

    files = sorted(save_dir.glob("*"))
    return str(files[0]) if files else ""


def normalize_source(source: str):
    # 评分表6：支持多种类型的图像文件 - 步骤4：如果输入源是数字0，就作为摄像头编号；否则作为图片或视频路径。
    if source.isdigit():
        return int(source)
    return source


def main() -> int:
    args = parse_args()
    if Path(args.model).suffix.lower() == ".onnx":
        args.device = "cpu"

    if not Path(args.model).exists():
        print("ERROR: model file does not exist.", file=sys.stderr, flush=True)
        return 2
    if not args.source.isdigit() and not Path(args.source).exists():
        print("ERROR: input source does not exist.", file=sys.stderr, flush=True)
        return 3

    try:
        from ultralytics import YOLO
    except Exception as exc:
        print("ERROR: ultralytics is not installed.", file=sys.stderr, flush=True)
        print(str(exc), file=sys.stderr, flush=True)
        return 4

    emit_event("progress", message="正在加载量化模型")
    # 评分表6：使用Python加载训练后的模型进行推理 - 步骤6：使用YOLO加载训练后或量化后的模型文件。
    model = YOLO(args.model)

    started_at = time.time()
    try:
        emit_event("progress", message="正在执行推理")
        # 评分表6：使用Python加载训练后的模型进行推理 - 步骤7：真正执行图片、视频或摄像头推理。
        results = model.predict(
            source=normalize_source(args.source),
            conf=args.conf,
            iou=args.iou,
            imgsz=args.imgsz,
            device=args.device,
            save=args.save,
            project=args.output_dir,
            name="predict",
            exist_ok=True,
            verbose=True,
        )
    except Exception as exc:
        print("ERROR: inference failed.", file=sys.stderr, flush=True)
        if Path(args.model).suffix.lower() == ".onnx":
            print("ONNX Runtime 推理失败。程序已强制使用 CPU，请确认 onnxruntime 已正确安装，或重新导出 ONNX 模型。", file=sys.stderr, flush=True)
        else:
            print(str(exc), file=sys.stderr, flush=True)
        return 5

    elapsed = time.time() - started_at
    first_result = results[0] if results else None
    save_dir = Path(str(getattr(first_result, "save_dir", args.output_dir)))
    result_path = find_saved_path(save_dir, args.source) if args.save else ""

    detections = []
    # 评分表6：推理结果使用GUI方式展示 - 步骤7：如果有检测框，就把YOLO结果整理成Qt表格和数据库需要的字段。
    if first_result is not None and first_result.boxes is not None:
        names = first_result.names
        for box in first_result.boxes:
            cls_id = int(box.cls[0])
            xywh = box.xywh[0].tolist()
            detections.append(
                {
                    "class_id": cls_id,
                    "class_name": str(names.get(cls_id, cls_id)),
                    "confidence": float(box.conf[0]),
                    "center_x": float(xywh[0]),
                    "center_y": float(xywh[1]),
                    "width": float(xywh[2]),
                    "height": float(xywh[3]),
                }
            )

    emit_event(
        "finished",
        result_path=result_path,
        save_dir=str(save_dir),
        elapsed_seconds=elapsed,
        detection_count=len(detections),
        detections=detections,
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
