import argparse
import json
import shutil
import sys
from pathlib import Path


STRUCTURED_PREFIX = "__AIVISION_QUANT__ "


def emit_progress(percent: int, stage: str, message: str, output_model: str = "") -> None:
    # 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤7：把量化进度打包成JSON发回Qt界面。
    payload = {
        "event": "progress",
        "percent": percent,
        "stage": stage,
        "message": message,
        "output_model": output_model,
    }
    print(f"{STRUCTURED_PREFIX}{json.dumps(payload, ensure_ascii=True)}", flush=True)


def emit_finished(output_model: str, format_name: str, quant_type: str) -> None:
    payload = {
        "event": "finished",
        "output_model": output_model,
        "format": format_name,
        "quant_type": quant_type,
    }
    print(f"{STRUCTURED_PREFIX}{json.dumps(payload, ensure_ascii=True)}", flush=True)


def parse_args() -> argparse.Namespace:
    # 评分表4：量化类型：训练后量化或量化感知训练 - 步骤5：接收Qt传来的模型路径、量化类型和导出格式。
    parser = argparse.ArgumentParser(description="AIVisionApp quantization entry")
    parser.add_argument("--model", required=True)
    parser.add_argument("--output-dir", required=True)
    parser.add_argument("--calib-dir", default="")
    parser.add_argument("--quant-type", choices=["dynamic_int8", "static_int8", "fp16"], required=True)
    parser.add_argument("--format", choices=["onnx", "openvino", "ncnn"], required=True)
    parser.add_argument("--imgsz", type=int, default=640)
    return parser.parse_args()


def ensure_data_yaml(calib_dir: str) -> str:
    if not calib_dir:
        return ""
    data_yaml = Path(calib_dir) / "data.yaml"
    if data_yaml.exists():
        return str(data_yaml)
    raise FileNotFoundError("calibration directory does not contain data.yaml")


def copy_export(src: Path, output_dir: Path) -> Path:
    output_dir.mkdir(parents=True, exist_ok=True)
    target = output_dir / src.name
    if target.exists():
        if target.is_dir():
            shutil.rmtree(target)
        else:
            target.unlink()
    if src.is_dir():
        shutil.copytree(src, target)
    else:
        shutil.copy2(src, target)
    return target


def find_openvino_entry(export_dir: Path) -> Path:
    xml_files = list(export_dir.glob("*.xml"))
    if xml_files:
        return xml_files[0]
    return export_dir


def quantize_onnx(model_path: str, output_dir: Path, quant_type: str, imgsz: int) -> Path:
    from ultralytics import YOLO

    # 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤8：先用YOLO加载.pt模型。
    model = YOLO(model_path)
    emit_progress(20, "导出 ONNX", "正在导出 ONNX 模型")
    # 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤9：把PyTorch模型导出成ONNX模型。
    exported_path = Path(model.export(format="onnx", imgsz=imgsz, half=(quant_type == "fp16"), simplify=True))

    if quant_type == "dynamic_int8":
        emit_progress(55, "dynamic INT8 quantization", "running ONNX Runtime dynamic quantization", str(exported_path))
        try:
            from onnxruntime.quantization import QuantType, quantize_dynamic
        except Exception as exc:
            raise RuntimeError("onnxruntime is not installed") from exc

        quantized_path = exported_path.with_name(f"{exported_path.stem}_int8.onnx")
        # 评分表4：量化途径：ONNX Runtime或其他量化 - 步骤10：调用ONNX Runtime的quantize_dynamic执行动态INT8量化。
        quantize_dynamic(
            model_input=str(exported_path),
            model_output=str(quantized_path),
            weight_type=QuantType.QInt8,
        )
        exported_path = quantized_path

    if quant_type == "static_int8":
        raise RuntimeError("ONNX export currently supports dynamic INT8 only; use dynamic_int8 or OpenVINO.")

    emit_progress(80, "collect output", "copying quantized model to output directory", str(exported_path))
    return copy_export(exported_path, output_dir)


def quantize_openvino(model_path: str, output_dir: Path, quant_type: str, imgsz: int, calib_dir: str) -> Path:
    from ultralytics import YOLO

    data_yaml = ensure_data_yaml(calib_dir) if quant_type == "static_int8" else ""
    model = YOLO(model_path)
    emit_progress(20, "导出 OpenVINO", "正在导出 OpenVINO 模型")
    kwargs = {"format": "openvino", "imgsz": imgsz}
    if quant_type == "fp16":
        kwargs["half"] = True
    elif quant_type == "static_int8":
        kwargs["int8"] = True
        kwargs["data"] = data_yaml
    else:
        raise RuntimeError("OpenVINO does not support dynamic_int8 here; use static_int8 or fp16.")

    exported_path = Path(model.export(**kwargs))
    emit_progress(80, "collect output", "copying OpenVINO model to output directory", str(exported_path))
    copied = copy_export(exported_path, output_dir)
    return find_openvino_entry(copied)


def quantize_ncnn(model_path: str, output_dir: Path, quant_type: str, imgsz: int) -> Path:
    if quant_type != "fp16":
        raise RuntimeError("NCNN export currently supports fp16 only.")

    from ultralytics import YOLO

    model = YOLO(model_path)
    emit_progress(20, "导出 NCNN", "正在导出 NCNN 模型")
    exported_path = Path(model.export(format="ncnn", imgsz=imgsz, half=True))
    emit_progress(80, "collect output", "copying NCNN model to output directory", str(exported_path))
    return copy_export(exported_path, output_dir)


def main() -> int:
    args = parse_args()
    model_path = Path(args.model)
    output_dir = Path(args.output_dir)

    if not model_path.exists():
        print("ERROR: model file does not exist.", file=sys.stderr, flush=True)
        return 2

    try:
        from ultralytics import YOLO  # noqa: F401
    except Exception as exc:
        print("ERROR: ultralytics is not installed.", file=sys.stderr, flush=True)
        print(str(exc), file=sys.stderr, flush=True)
        return 3

    emit_progress(5, "prepare environment", "checking quantization arguments")

    try:
        if args.format == "onnx":
            final_path = quantize_onnx(str(model_path), output_dir, args.quant_type, args.imgsz)
        elif args.format == "openvino":
            final_path = quantize_openvino(str(model_path), output_dir, args.quant_type, args.imgsz, args.calib_dir)
        else:
            final_path = quantize_ncnn(str(model_path), output_dir, args.quant_type, args.imgsz)
    except Exception as exc:
        print("ERROR: model quantization failed.", file=sys.stderr, flush=True)
        print(str(exc), file=sys.stderr, flush=True)
        return 4

    emit_progress(100, "quantization finished", "quantization finished; the model can be loaded on inference page", str(final_path))
    emit_finished(str(final_path), args.format, args.quant_type)
    return 0


if __name__ == "__main__":
    sys.exit(main())
