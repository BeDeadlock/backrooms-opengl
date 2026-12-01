#version 330 core
in vec2 vUV;
in vec4 vColor;

out vec4 FragColor;

void main()
{
    vec2 d = vUV - vec2(0.5);
    float r = length(d) * 2.0;
    float a = pow(max(0.0, 1.0 - r), 3.0);
    FragColor = vec4(vColor.rgb * a * 1.6, a * vColor.a);
}
