public class Sample3 {
    private final int value = 3;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample3().add(1));
    }
}
