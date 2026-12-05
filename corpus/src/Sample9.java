public class Sample9 {
    private final int value = 9;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample9().add(1));
    }
}
