% Copyright (c) 2026, Systems and Standards Group, Institute of Energy Conversion, University of Delaware
function lines = python_field_override(label, kind)
  % PYTHON output only.  Most numeric fields of J3068/1 clause 6.1 and
  % J3068/2 clause 7.3 use all ones for Not Available, FE.. for Error and
  % FB..-FD.. for Reserved, which is what print_rvcd_value writes by default.
  % The fields below define their values differently.  Returns the decoder
  % lines for such a field ('%V' stands for the field name), or {} for every
  % other field.  kind is 'number' (print_rvcd_value) or 'string' (the
  % multi-page string path).
  lines = {};
  if strcmp(kind, 'string')
    % 7.3.2, 7.3.16, 7.3.49: 56-bit times, 1 s per bit from 1970-01-01, not text
    if any(strcmp(label, {'EvCertificationDate', 'EvUpdateTime', 'SeUpdateTimeEVSE'}))
      lines = {'%V = format_j3072_time(databytes[1:8])  # 56-bit time, not text', ...
               'result_display.append(f"    %V Page: {page}: {%V}")', ...
               'update_op_data("%V", %V)'};
    end
    return
  end
  if strcmp(label, 'EvJ2012DtcCount')
    % 6.1.33: 7-bit count 0-125; 7E = more than 125 occurrences, 7F = N/A; no Error value
    lines = {'if %V >= 0x7F:', '    update_op_data("%V", f"N/A")', ...
             'elif %V == 0x7E:', '    update_op_data("%V", f"More than 125 count")', ...
             'else:', '    update_op_data("%V", f"{(%V)} count")'};
  elseif strcmp(label, 'EvRemGridCode')
    % 7.3.14: count 0-250; FF = N/A (no further codes); no Error value
    lines = {'if %V >= 0xFF:', '    update_op_data("%V", f"N/A")', ...
             'elif %V >= 0xFB:', '    update_op_data("%V", f"Reserved 0x{%V:02X}")', ...
             'else:', '    update_op_data("%V", f"{(%V)} count")'};
  elseif strcmp(label, 'EvNumberJ2012Dtcs')
    % 6.1.43: count 0-250; FB = subsequent DTC, FE = Error, FF = N/A
    lines = {'if %V >= 0xFF:', '    update_op_data("%V", f"N/A")', ...
             'elif %V >= 0xFE:', '    update_op_data("%V", f"Error")', ...
             'elif %V == 0xFB:', '    update_op_data("%V", f"Subsequent DTC")', ...
             'elif %V >= 0xFB:', '    update_op_data("%V", f"Reserved 0x{%V:02X}")', ...
             'else:', '    update_op_data("%V", f"{(%V)} count")'};
  elseif ~isempty(regexp(label, '^EvSupGridCode\d+$', 'once'))
    % 7.3.15: codes 0001-0004 and 7000-7FFA; 7FFF/FFFF = N/A (unused); no Error value
    lines = {'if %V in (0x7FFF, 0xFFFF):', '    update_op_data("%V", f"N/A")', ...
             'elif 0x0001 <= %V <= 0x0004 or 0x7000 <= %V <= 0x7FFA:', '    update_op_data("%V", f"0x{%V:04X}")', ...
             'else:', '    update_op_data("%V", f"Reserved 0x{%V:04X}")'};
  elseif any(strcmp(label, {'EvPwrCtrlModesSpt', 'SePwrCtrlModesSpt'}))
    % 7.3.13, 7.3.48: bitmask, one bit per supported mode
    lines = {'update_op_data("%V", f"0x{%V:04X}")  # bitmask: one bit per supported mode'};
  end
end
