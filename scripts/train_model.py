import argparse
import json
import os
import sys
import time


STRUCTURED_PREFIX = "__AIVISION_PROGRESS__ "


def emit_event(event: str, **payload) -> None:
    # 评分表2：实时显示训练过程信息 - 步骤8：Python把训练进度和指标打包成JSON发回Qt。
    message = {"event": event, **payload}
    print(f"{STRUCTURED_PREFIX}{json.dumps(message, ensure_ascii=False)}", flush=True)


def build_parser() -> argparse.ArgumentParser:
    # 评分表2：训练时的超参数在界面上设置 - 步骤6：接收Qt传来的epochs、batch、imgsz、学习率等参数。
    parser = argparse.ArgumentParser(description="AIVisionApp training entry")
    parser.add_argument("--data", required=True)
    parser.add_argument("--dataset-dir", required=True)
    parser.add_argument("--output-dir", required=True)
    parser.add_argument("--model", required=True)
    parser.add_argument("--project-name", required=True)
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--optimizer", default="auto")
    parser.add_argument("--epochs", type=int, default=100)
    parser.add_argument("--batch", type=int, default=16)
    parser.add_argument("--imgsz", type=int, default=640)
    parser.add_argument("--lr0", type=float, default=0.01)
    parser.add_argument("--momentum", type=float, default=0.937)
    parser.add_argument("--weight-decay", type=float, default=0.0005)
    parser.add_argument("--workers", type=int, default=4)
    return parser


def build_epoch_callback(total_epochs: int):
    # 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤6：每轮训练结束后收集loss、precision、recall、mAP。
    def _callback(trainer) -> None:
        losses = trainer.label_loss_items(trainer.tloss, prefix="train")
        metrics = getattr(trainer, "metrics", {}) or {}
        lr_values = getattr(trainer, "lr", {}) or {}

        emit_event(
            "epoch_end",
            epoch=int(trainer.epoch + 1),
            total_epochs=int(total_epochs),
            box_loss=float(losses.get("train/box_loss", 0.0)),
            cls_loss=float(losses.get("train/cls_loss", 0.0)),
            dfl_loss=float(losses.get("train/dfl_loss", 0.0)),
            precision=float(metrics.get("metrics/precision(B)", 0.0)),
            recall=float(metrics.get("metrics/recall(B)", 0.0)),
            map50=float(metrics.get("metrics/mAP50(B)", 0.0)),
            map5095=float(metrics.get("metrics/mAP50-95(B)", 0.0)),
            lr=float(next(iter(lr_values.values()), 0.0)),
            save_dir=str(getattr(trainer, "save_dir", "")),
        )

    return _callback


def build_start_callback(project_name: str, output_dir: str):
    def _callback(trainer) -> None:
        emit_event(
            "train_start",
            project_name=project_name,
            save_dir=str(getattr(trainer, "save_dir", os.path.join(output_dir, project_name))),
        )

    return _callback


def build_end_callback(project_name: str, output_dir: str):
    def _callback(trainer) -> None:
        emit_event(
            "train_end",
            project_name=project_name,
            save_dir=str(getattr(trainer, "save_dir", os.path.join(output_dir, project_name))),
        )

    return _callback


def main() -> int:
    args = build_parser().parse_args()

    print("=== AIVisionApp Training ===", flush=True)
    print(f"Dataset YAML: {args.data}", flush=True)
    print(f"Dataset Dir : {args.dataset_dir}", flush=True)
    print(f"Output Dir  : {args.output_dir}", flush=True)
    print(f"Model       : {args.model}", flush=True)
    print(f"Epochs      : {args.epochs}", flush=True)
    print(f"Batch       : {args.batch}", flush=True)
    print(f"ImgSize     : {args.imgsz}", flush=True)
    print(f"Device      : {args.device}", flush=True)
    print(f"Optimizer   : {args.optimizer}", flush=True)

    if not os.path.exists(args.data):
        print("ERROR: data.yaml does not exist.", file=sys.stderr, flush=True)
        return 2

    os.makedirs(args.output_dir, exist_ok=True)

    try:
        from ultralytics import YOLO
    except Exception as exc:  # pragma: no cover
        print(
            "ERROR: failed to import ultralytics. "
            "Please run: pip install ultralytics",
            file=sys.stderr,
            flush=True,
        )
        print(str(exc), file=sys.stderr, flush=True)
        return 3

    started_at = time.time()
    try:
        model = YOLO(args.model)
        # 评分表2：实时显示训练过程信息 - 步骤9：训练开始时通知Qt，界面会显示训练已启动。
        model.add_callback("on_train_start", build_start_callback(args.project_name, args.output_dir))
        # 评分表2：训练后的性能指标与模型文件信息在软件上显示 - 步骤7：每轮结束时把指标传回Qt。
        model.add_callback("on_fit_epoch_end", build_epoch_callback(args.epochs))
        model.add_callback("on_train_end", build_end_callback(args.project_name, args.output_dir))
        # 评分表2：C++调用Python训练程序 - 步骤7：真正的YOLO训练在model.train这里执行。
        results = model.train(
            data=args.data,
            epochs=args.epochs,
            batch=args.batch,
            imgsz=args.imgsz,
            lr0=args.lr0,
            momentum=args.momentum,
            weight_decay=args.weight_decay,
            device=args.device,
            optimizer=args.optimizer,
            workers=args.workers,
            project=args.output_dir,
            name=args.project_name,
            verbose=True,
            save=True,
            plots=True,
        )
    except Exception as exc:  # pragma: no cover
        print("ERROR: training failed.", file=sys.stderr, flush=True)
        print(str(exc), file=sys.stderr, flush=True)
        return 4

    elapsed = time.time() - started_at
    save_dir = getattr(results, "save_dir", "")
    best_path = os.path.join(str(save_dir), "weights", "best.pt") if save_dir else ""
    last_path = os.path.join(str(save_dir), "weights", "last.pt") if save_dir else ""

    print("=== Training Finished ===", flush=True)
    print(f"Elapsed Seconds: {elapsed:.2f}", flush=True)
    print(f"Save Dir: {save_dir}", flush=True)
    print(f"Best Weight: {best_path}", flush=True)
    print(f"Last Weight: {last_path}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
