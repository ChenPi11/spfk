#!/usr/bin/env python3
import sys
import matplotlib.pyplot as plt
import numpy as np

plt.rcParams["font.family"] = ["WenQuanYi Zen Hei", "Noto Sans CJK SC", "SimHei"]

def main():
    est = []   # 估计值 (sp.expectation())
    true = []  # 真实值 (std::abs(std::sin(x/10)))

    # 从 stdin 读取数据
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) >= 2:
            try:
                e = float(parts[0])
                t = float(parts[1])
                est.append(e)
                true.append(t)
            except ValueError:
                continue

    if not est or not true:
        print("错误：没有读取到有效数据。", file=sys.stderr)
        sys.exit(1)

    # 确保两者长度一致
    n = min(len(est), len(true))
    est = est[:n]
    true = true[:n]
    x = list(range(n))  # 行号作为 x 坐标

    # 计算误差
    errors = [est[i] - true[i] for i in range(n)]
    rmse = np.sqrt(np.mean(np.square(errors)))
    mae = np.mean(np.abs(errors))
    print(f"RMSE = {rmse:.6e}")
    print(f"MAE  = {mae:.6e}")

    # 创建绘图
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(10, 8), sharex=True)

    # 上子图：两条曲线
    ax1.plot(x, est, label='估计值 (sp.expectation())', marker='.', linestyle='-', linewidth=1, markersize=2)
    ax1.plot(x, true, label='真实值 (abs(sin(x/10)))', marker='.', linestyle='--', linewidth=1, markersize=2)
    ax1.set_ylabel('y 值')
    ax1.legend()
    ax1.grid(True)

    # 下子图：误差
    ax2.plot(x, errors, color='red', label='误差 (估计值 - 真实值)', marker='.', linestyle='-', linewidth=1, markersize=2)
    ax2.axhline(y=0, color='black', linestyle=':', linewidth=0.8)
    ax2.set_xlabel('行号 (x)')
    ax2.set_ylabel('误差')
    ax2.legend()
    ax2.grid(True)

    plt.tight_layout()
    plt.show()

if __name__ == '__main__':
    main()