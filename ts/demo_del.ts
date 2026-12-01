// 调用 rust_demo 的 post_del 符号（当前 examples/rust_demo 尚未导出，需按实际导出调整）。
// 前置：把 rust_demo 产物放到运行目录的 libary/（Windows 为 rust_demo.dll）。
export const local_del = async (name_prompt: string): Promise<any> => {
  try {
    const response = await fetch("http://127.0.0.1:44944/rust_demo", {
      method: "POST",
      headers: {
        "Content-Type": "application/libary",  // Corrected the content-type
        "FFI-Symbol": "del", 
      },
      body: JSON.stringify({
        "num1": 10,
        "num2": 5,
      }),
    });
    if (!response.ok) {
      throw new Error(`HTTP 错误: ${response.status} - ${response.statusText}`);
    }
    const data = await response.json();
    if (data.code === 200) {
      console.log("info", data.msg);
      return data.data;
    } else {
      throw new Error(`err info: ${data.msg}`);
    }
  } catch (err) {
    console.error("发送失败:", err);
    return err;
  }
};

const res = await local_del("");
console.log(res);
