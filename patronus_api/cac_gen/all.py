import pandas as pd
from ss31 import generate_bytes, calculate_length, determine_rw
from ss32 import generate_umas_address
from ss33 import generate_pccc_address

def process_excel(input_file, output_file):
    df = pd.read_excel(input_file)

    results = []
    for index, row in df.iterrows():
        protocol_type = row.iloc[0].strip().lower()
        input_str = row.iloc[1]
        plc_number = 0

        if protocol_type == 's7comm':
            plc_number = 1
            address = generate_bytes(input_str)
            if all(isinstance(x, int) for x in address):
              address = ' '.join(format(x, '02X') for x in address)
            else:
                try:
                    address = ' '.join(format(int(x), '02X') for x in address)
                except ValueError:
                    address = '00 00 00 00 00 00'
            length = calculate_length(input_str)
            rw = determine_rw(input_str)
        elif protocol_type == 'umas':
            plc_number = 2
            address = generate_umas_address(input_str)
            print(address)
            if "W" in input_str:
                length = 16
            elif "F" in input_str:
                length = 32
            else:
                length = 1
            rw = "R" if "I" in input_str else "R/W"
        elif protocol_type == 'pccc':
            plc_number = 3
            address = generate_pccc_address(input_str)
            length = 1 if "/" in input_str else 16
            rw = "R" if "I" in input_str else "R/W"
        else:

            address = [0] * 6
            length = None
            rw = None

        results.append([protocol_type, input_str, plc_number, address, length, rw])

    results_df = pd.DataFrame(results, columns=[
        '协议类型', '输入字符串', 'PLC号', '地址', '长度', 'RW'
    ])

    results_df.to_excel(output_file, index=False)
    print(f"处理完成，结果已保存到 {output_file}")

input_file = 'protocol_input.xlsx'
output_file = 'protocol_output.xlsx'
process_excel(input_file, output_file)